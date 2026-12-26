#!/bin/bash
# MiniDock Lite 1.0.0 - Linux -> Windows x64 cross build (llvm-mingw, no Windows needed)
# Usage: ./build_cross_linux.sh        (output: ./MiniDockLite.exe and ./minidock_tap.dll)
set -e
cd "$(dirname "$0")"
V=20241119
TCN=llvm-mingw-$V-ucrt-ubuntu-20.04-x86_64
TC="$(pwd)/../_toolchain/$TCN"
if [ ! -x "$TC/bin/x86_64-w64-mingw32-gcc" ]; then
  mkdir -p ../_toolchain
  echo "[0/3] downloading llvm-mingw ($V) ..."
  curl -L -o ../_toolchain/llvm.tar.xz "https://github.com/mstorsjo/llvm-mingw/releases/download/$V/$TCN.tar.xz"
  tar -C ../_toolchain -xf ../_toolchain/llvm.tar.xz
fi
export PATH="$TC/bin:$PATH"
echo "[1/3] resources"
x86_64-w64-mingw32-windres -O coff -Ires res/app.rc -o build_res.o
echo "[2/3] MiniDockLite.exe"
x86_64-w64-mingw32-gcc -Oz -fms-extensions -ffunction-sections -fdata-sections -fno-ident \
  -fmerge-all-constants -fno-math-errno -mwindows -s -static-libgcc \
  -Wl,--gc-sections,--strip-all,--file-alignment=512,--disable-reloc-section,--no-insert-timestamp,--icf=all \
  -Wl,--major-os-version=6,--minor-os-version=1 -Wl,--major-subsystem-version=6,--minor-subsystem-version=1 \
  -o MiniDockLite.exe minidock.c modules/battery_health/battery_health.c modules/temperature/temperature.c build_res.o \
  -lgdiplus -lole32 -loleaut32 -lshell32 -lshlwapi -luser32 -lgdi32 -lcomctl32 -lcomdlg32 -lsetupapi -luuid -lwbemuuid \
  -lurlmon -lversion -ldwmapi -ladvapi32 -lpsapi -luxtheme -liphlpapi -limm32 -lwtsapi32 -lpowrprof -lmsimg32 -lwinmm
echo "[3/3] minidock_tap.dll"
x86_64-w64-mingw32-g++ -Os -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -shared -static -s -fno-exceptions -fno-rtti -Wl,--gc-sections -o minidock_tap.dll modules/taskbar_tap/tap.cpp -lole32 -loleaut32 -luser32 -luuid
rm -f build_res.o
ls -l MiniDockLite.exe minidock_tap.dll
