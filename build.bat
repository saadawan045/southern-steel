@echo off
rem Usage: build.bat <JUCE folder> <short build folder>
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist "%~2\build.ninja" cmake -S "%~dp0." -B "%~2" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DJUCE_DIR=%~1" || exit /b 1
cmake --build "%~2" --target SouthernSteel_VST3 SteelCheck
