@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /utf-8 /I. /Ibuild/release/_deps/nlohmann_json-src/include work/check-combat-camera.cpp /Fework/check-combat-camera.exe /Fowork/check-combat-camera.obj >work/check-combat-camera-build.log 2>&1
if errorlevel 1 exit /b 1
work\check-combat-camera.exe
