@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if not defined CAPSTONE_ROOT set "CAPSTONE_ROOT=%CD%\.deps\capstone"
for %%i in ("%CAPSTONE_ROOT%") do set "CAPSTONE_ROOT=%%~fi"
if not exist "%CAPSTONE_ROOT%\include\capstone\capstone.h" goto :dependency
if not exist "%CAPSTONE_ROOT%\lib\capstone.dll" goto :dependency
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :toolchain
for /f "usebackq tokens=*" %%v in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%v"
if not defined VSPATH goto :toolchain
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :fail
set "N=%CD%\src\native"
set "R=%CD%\build\Runtime"
set "O=%CD%\build\obj"
if not exist "%R%" mkdir "%R%" || goto :fail
if not exist "%O%" mkdir "%O%" || goto :fail
set "FLAGS=/nologo /utf-8 /MT /O2 /W4 /WX /EHsc /std:c++17 /permissive-"
cl %FLAGS% /c /I"%CAPSTONE_ROOT%\include" /Fo"%O%\\" "%N%\wing.cpp" "%N%\primary.cpp" "%N%\provider\local-room.cpp" "%N%\provider\local-snl.cpp" "%N%\provider\primary-view.cpp" "%N%\provider\request.cpp"
if errorlevel 1 goto :fail
link /nologo /dll /out:"%R%\wing.dll" /implib:"%O%\wing.lib" "%O%\wing.obj" "%O%\primary.obj" "%O%\local-room.obj" "%O%\local-snl.obj" "%O%\primary-view.obj" "%O%\request.obj" /opt:ref
if errorlevel 1 goto :fail
for %%f in (history-read quick-start menu-service) do (
    cl %FLAGS% /LD /Fo"%O%\%%f.obj" "%N%\%%f.cpp" /link /out:"%R%\%%f.dll" /implib:"%O%\%%f.lib"
    if errorlevel 1 goto :fail
)
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /codepage:65001 /optimize+ /platform:x64 /out:"%R%\MenuSession.exe" src\service\MenuSession.cs
if errorlevel 1 goto :fail
for %%f in (src\lua\*.lua config\*.ini data\catalog.tsv tools\audit-*.py) do (
    copy /Y "%%f" "%R%\" >nul || goto :fail
)
copy /Y "%CAPSTONE_ROOT%\lib\capstone.dll" "%R%\" >nul || goto :fail
echo Local build ready in build\Runtime
popd
exit /b 0
:toolchain
echo Install Visual Studio 2022 C++ x64 tools and Windows SDK.
goto :fail
:dependency
echo Install capstone 5.0.6 in .deps or set CAPSTONE_ROOT. See README.md.
:fail
popd
exit /b 1
