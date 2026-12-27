@echo off
setlocal
rem Builds the mod and the test programs (32-bit). Output: subfolder out
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -property installationPath`) do set "VS=%%i"
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VS%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
set OPT=/nologo /std:c++17 /O2 /MT /W4 /EHsc /arch:IA32 /Foout\ 
set LIBS=dinput8.lib dxguid.lib user32.lib bcrypt.lib
cl %OPT% shiftertest.cpp /Feout\shiftertest.exe /link %LIBS% || exit /b 1
if exist hshifter.cpp cl %OPT% /LD hshifter.cpp /Feout\FlatOut2_HShifter.asi /link %LIBS% || exit /b 1
if exist hooktest.cpp cl %OPT% hooktest.cpp /Feout\hooktest.exe /link /BASE:0x20000000 /FIXED /DYNAMICBASE:NO %LIBS% || exit /b 1
