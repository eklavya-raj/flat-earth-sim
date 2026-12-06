@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
cl /nologo /utf-8 /O2 /openmp:llvm /EHsc /std:c++17 /W3 /MT water.cpp /Fe:water.exe || exit /b 1
