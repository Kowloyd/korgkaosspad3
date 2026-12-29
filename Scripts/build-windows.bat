@echo off
rem Needs Visual Studio 2022 (Desktop development with C++), CMake and Git.
setlocal
cd /d "%~dp0.."
cmake -S . -B build -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1
ctest --test-dir build -C Release --output-on-failure || exit /b 1
echo.
echo Application: build\KP3Standalone_artefacts\Release\KP3 Control Center.exe
echo VST3:        build\KP3Plugin_artefacts\Release\VST3\KP3 Control Center.vst3
echo Copy the .vst3 folder to C:\Program Files\Common Files\VST3
