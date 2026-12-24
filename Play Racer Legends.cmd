@echo off
cd /d "%~dp0"
if not exist native\build\racer.exe (
  cmake -G Ninja -S native -B native/build || goto failed
  cmake --build native/build || goto failed
)
start "" native\build\racer.exe
exit /b
:failed
echo Building needs CMake, Ninja and GCC 13 or newer. See README.md.
pause
