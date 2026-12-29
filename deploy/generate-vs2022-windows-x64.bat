@echo off

if not exist "build\vs2022-windows-x64" mkdir build\vs2022-windows-x64
cd build\vs2022-windows-x64

cmake -G "Visual Studio 17 2022" -DCMAKE_GENERATOR_PLATFORM=x64 -DAMBEO_SYSTEM_PROCESSOR=x64 ..\..\..
if ERRORLEVEL 1 exit /b %ERRORLEVEL%

cd ..
cd ..
