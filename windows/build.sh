#!/bin/sh
# Збірка InfiniTask.exe для Windows (крос-компіляція MinGW-w64 з Linux або MSYS2)
set -e
cd "$(dirname "$0")"
OUT=${1:-InfiniTask.exe}
x86_64-w64-mingw32-windres app.rc -O coff -o app.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -s -municode -mwindows -Wall -Wno-missing-braces -Wno-misleading-indentation -Wno-unused-variable \
  -o "$OUT" main.cpp app.res \
  -static -static-libgcc -static-libstdc++ -lgdiplus -ldwmapi -lole32 -luuid -lcomctl32 -lshell32 -ladvapi32 -lgdi32 -luser32
echo "OK: $OUT"
