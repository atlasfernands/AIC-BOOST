#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export SOURCE_DATE_EPOCH=1798416000
CXX=x86_64-w64-mingw32-clang++
RC=x86_64-w64-mingw32-windres
mkdir -p out
opts=(-std=c++17 -O2 -Wall -Wextra -Wno-unqualified-std-cast-call -DUNICODE -D_UNICODE -municode -mwindows -static -s -Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va)
libs=(-ladvapi32 -lole32 -lshell32 -luuid -luser32 -lgdi32)
if [[ "${1:-}" != "--package" ]]; then
"$RC" -i boost.rc -O coff -o out/boost.o
"$CXX" "${opts[@]}" win.cpp out/boost.o -o out/AIC-Boost.exe "${libs[@]}" -lpowrprof -ldnsapi -liphlpapi -lgdiplus -ldwmapi -ltdh -lwlanapi -ld3d9 -lcomdlg32 -lwtsapi32 -lws2_32
fi
"$RC" -i remove.rc -O coff -o out/remove.o
"$CXX" "${opts[@]}" -DREMOVE_APP setup.cpp out/remove.o -o out/Desinstalar.exe "${libs[@]}"
"$RC" -i setup.rc -O coff -o out/setup.o
"$CXX" "${opts[@]}" setup.cpp out/setup.o -o out/AIC-Boost-0.7.3-Setup-x64.exe "${libs[@]}"
sha256sum out/*.exe
