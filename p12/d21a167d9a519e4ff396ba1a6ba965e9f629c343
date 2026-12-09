@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /Iengine /Ibuild/release/_deps/glm-src work/check-walk-headings.cpp /Fework/check-walk-headings.exe /Fowork/check-walk-headings.obj >work/check-walk-headings-build.log 2>&1
if errorlevel 1 exit /b 1
work\check-walk-headings.exe
