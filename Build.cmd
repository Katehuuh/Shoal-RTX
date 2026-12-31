@echo off
rem Needs Visual Studio 2022, CMake, CUDA 12.8 and the OptiX SDK. Jolt is fetched by CMake.
setlocal
cmake -S "%~dp0." -B "%~dp0build" -G "Visual Studio 17 2022" -A x64
if errorlevel 1 exit /b 1
cmake --build "%~dp0build" --config Release --target Shoal --parallel
endlocal
