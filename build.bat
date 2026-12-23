@echo off
:: Software Renderer - MSVC build (run from a "Developer Command Prompt").
::
::   build.bat         build the Win32 viewer, the headless CLI and the tests into build\
::   build.bat test    ...and run the unit tests

setlocal
cd /d "%~dp0"
if not exist build mkdir build

set CFLAGS=/nologo /std:c11 /W3 /WX /O2 /Zi /D_CRT_SECURE_NO_WARNINGS
set CORE=src\core\image.c src\core\draw.c src\core\mesh.c src\core\render.c

cl %CFLAGS% /Fobuild\ /Fdbuild\ /Febuild\srender_win32.exe src\win32\win32_main.c %CORE% /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib || exit /b 1
cl %CFLAGS% /Fobuild\ /Fdbuild\ /Febuild\srender.exe src\cli\main.c %CORE% || exit /b 1
cl %CFLAGS% /Fobuild\ /Fdbuild\ /Febuild\test_core.exe tests\test_core.c %CORE% || exit /b 1

if /i "%1"=="test" build\test_core.exe || exit /b 1
endlocal
