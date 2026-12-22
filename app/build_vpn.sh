#!/usr/bin/env bash
# Run inside the "terceiros" directory with the corresponding archives.
set -euo pipefail
export SOURCE_DATE_EPOCH=1797638400
sha256sum -c <<'CHECK'
159bd402bac1dfba4aafb021bf788be6a18b2238d1214d60fdc6713a72cf1f32  ovpn.tar.gz
809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03  ssl.tar.gz
0b9ea5e4b4dc2c2764fde3383440af9a11a1ead3f2a4bbec674be40da384d10e  tap-windows.h
00eec5c362ee630f2a8482fcd7e7d810cd4f9d9b2b46252ddd0c566bddd5947f  ovpn-snapshot.tar.gz
CHECK
if [ ! -f wintun.zip ]; then curl -fsSL https://www.wintun.net/builds/wintun-0.14.1.zip -o wintun.zip; fi
echo '07c256185d6ee3652e09fa55c0b673e2624b565e02c4b9091c79ca7d2f24ef51  wintun.zip' | sha256sum -c -
unzip -p wintun.zip wintun/bin/amd64/wintun.dll > wintun.dll
unzip -p wintun.zip wintun/LICENSE.txt > wintun-license.txt
echo 'e5da8447dc2c320edc0fc52fa01885c103de8c118481f683643cacc3220dafce  wintun.dll' | sha256sum -c -
tar xzf ssl.tar.gz
tar xzf ovpn.tar.gz
tar xzf ovpn-snapshot.tar.gz openvpn-2.6.24/src/openvpnserv/eventmsg.mc
sdk="$PWD/openssl-3.5.10"
root="$PWD"
cd "$sdk"
perl Configure mingw64 --cross-compile-prefix=x86_64-w64-mingw32- no-shared no-tests --prefix="$root/sdk" --openssldir='C:/Program Files/Common Files/SSL'
make -j6 build_libs
make install_dev
cd "$root/openvpn-2.6.24"
export CPPFLAGS="-I$PWD/.."
export OPENSSL_CFLAGS="-I$sdk/include"
export OPENSSL_LIBS="-L$sdk -lssl -lcrypto -lws2_32 -lgdi32 -lcrypt32 -ladvapi32 -lbcrypt -luser32"
export CFLAGS="-O2 -ffunction-sections -fdata-sections"
export LDFLAGS="-static -Wl,--gc-sections,--no-insert-timestamp,--nxcompat,--dynamicbase,--high-entropy-va"
./configure --host=x86_64-w64-mingw32 --disable-lzo --disable-lz4 --disable-plugins --disable-dco --disable-unit-tests --disable-shared --enable-static
make -j4 -C src/compat
make -j4 -C src/openvpn
make -j4 -C src/openvpnserv
x86_64-w64-mingw32-strip src/openvpn/openvpn.exe -o ../openvpn.exe
x86_64-w64-mingw32-strip src/openvpnserv/openvpnserv.exe -o ../openvpnserv.exe
