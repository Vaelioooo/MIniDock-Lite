@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem MiniDock Lite 2.0.0 x64 source build
rem Preferred toolchain: ..\_toolchain\mingw64; PATH fallback is supported.
set "TC=%~dp0..\_toolchain\mingw64"
if exist "%TC%\bin\gcc.exe" set "PATH=%TC%\bin;%PATH%"

where gcc >nul 2>nul
if errorlevel 1 (
  echo [ERROR] MinGW-w64 x86_64 GCC not found.
  echo Install it or place it in ..\_toolchain\mingw64\bin.
  exit /b 1
)
where windres >nul 2>nul
if errorlevel 1 (
  echo [ERROR] windres not found. Install the MinGW-w64 resource compiler.
  exit /b 1
)

echo [1/2] compiling Windows resources...
windres -O coff -Ires res\app.rc -o build_res.o
if errorlevel 1 goto fail

echo [2/2] compiling and linking MiniDock Lite 2.0.0 x64...
gcc -Oz -fms-extensions -fno-ident -ffunction-sections ^
    -fmerge-all-constants -fno-math-errno ^
    -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-stack-protector ^
    -mwindows -s -static-libgcc ^
    -Wl,--gc-sections,--strip-all,--file-alignment=512,--disable-reloc-section,--no-insert-timestamp ^
    -Wl,--major-os-version=6,--minor-os-version=1 ^
    -Wl,--major-subsystem-version=6,--minor-subsystem-version=1 ^
    -o MiniDockLite.exe minidock.c modules\battery_health\battery_health.c modules\temperature\temperature.c build_res.o ^
    -lgdiplus -lole32 -loleaut32 -lshell32 -lshlwapi -luser32 -lgdi32 ^
    -lcomctl32 -lcomdlg32 -lsetupapi -luuid -lwbemuuid -lurlmon -lversion -ldwmapi -ladvapi32 ^
    -lpsapi -luxtheme -liphlpapi -limm32 -lwtsapi32 -lpowrprof -lmsimg32 ^
    -lwinmm
if errorlevel 1 goto fail

del /q build_res.o >nul 2>nul
echo.
echo [OK] MiniDockLite.exe created in this source folder.
for %%I in (MiniDockLite.exe) do echo [INFO] EXE size: %%~zI bytes
exit /b 0

:fail
del /q build_res.o >nul 2>nul
if exist MiniDockLite.exe del /q MiniDockLite.exe >nul 2>nul
echo [ERROR] Build failed. Review the compiler output above.
exit /b 1
