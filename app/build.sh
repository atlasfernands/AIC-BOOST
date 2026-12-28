#!/usr/bin/env bash
# Debian 13: g++-mingw-w64-x86-64-posix, binutils-mingw-w64-x86-64
set -eu
cd "$(dirname "$0")"
export SOURCE_DATE_EPOCH=1797638400
cc=x86_64-w64-mingw32-gcc-posix
cxx=x86_64-w64-mingw32-g++-posix
mkdir -p out
x86_64-w64-mingw32-windres --preprocessor="$cc" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -i boost.rc -O coff -o out/boost.o
"$cxx" -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -static -s \
  -Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va,-Map,out/boost.map \
  win.cpp out/boost.o -o out/AIC-Boost.exe -ladvapi32 -lpowrprof -ldnsapi -liphlpapi -lgdiplus -ldwmapi -ltdh -lwlanapi -ld3d9 -lcomdlg32 -lole32 -lshell32 -luuid -luser32 -lgdi32 -lwtsapi32 -lws2_32
x86_64-w64-mingw32-windres --preprocessor="$cc" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -i vpn.rc -O coff -o out/vpn.o
"$cxx" -std=c++17 -O2 -Wall -Wextra -Wno-cast-function-type -DUNICODE -D_UNICODE -municode -mwindows -static -s -Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va vpn.cpp out/vpn.o -o out/AIC-VPN.exe -ladvapi32 -liphlpapi -lshlwapi -lole32 -lshell32 -luuid -luser32 -lgdi32
sha256sum out/AIC-Boost.exe out/AIC-VPN.exe
