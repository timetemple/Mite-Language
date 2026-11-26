@echo off
setlocal EnableExtensions
set "SRC=%~dp0"
if "%SRC:~-1%"=="\" set "SRC=%SRC:~0,-1%"
set "DEST=%LOCALAPPDATA%\Mite"

echo ============================================
echo  Mite Language Installer
echo ============================================
echo.
echo Installing to: %DEST%
echo.

if not exist "%DEST%" mkdir "%DEST%"
if errorlevel 1 goto fail

echo Copying Luau-based runtime...
set "RUNTIME_SRC=%SRC%\mite-runtime"
if not exist "%RUNTIME_SRC%\mite.exe" set "RUNTIME_SRC=%SRC%"
if not exist "%DEST%\mite-runtime" mkdir "%DEST%\mite-runtime"
copy /Y "%RUNTIME_SRC%\mite.exe" "%DEST%\mite-runtime\" >nul
if errorlevel 1 goto fail
copy /Y "%RUNTIME_SRC%\mite-analyze.exe" "%DEST%\mite-runtime\" >nul
if errorlevel 1 goto fail
copy /Y "%RUNTIME_SRC%\mite-compile.exe" "%DEST%\mite-runtime\" >nul
if errorlevel 1 goto fail
copy /Y "%RUNTIME_SRC%\mite-run-file.cmd" "%DEST%\mite-runtime\" >nul
if errorlevel 1 goto fail

echo Copying setup files...
copy /Y "%SRC%\setup-mite.cmd" "%DEST%\" >nul
copy /Y "%SRC%\setup-mite.ps1" "%DEST%\" >nul
copy /Y "%SRC%\uninstall-mite.cmd" "%DEST%\" >nul
copy /Y "%SRC%\uninstall-mite.ps1" "%DEST%\" >nul
copy /Y "%SRC%\mite-language-0.1.0.vsix" "%DEST%\" >nul
copy /Y "%SRC%\README.md" "%DEST%\" >nul
copy /Y "%SRC%\welcome.mite" "%DEST%\" >nul
copy /Y "%SRC%\mite-logo.svg" "%DEST%\" >nul 2>&1
copy /Y "%SRC%\mite-logo.png" "%DEST%\" >nul 2>&1

echo Configuring Windows and VS Code...
call "%DEST%\setup-mite.cmd" /nopause
if errorlevel 1 goto fail

echo.
echo Mite installed successfully.
echo   Runtime: %DEST%\mite-runtime
echo   Sample:  %DEST%\welcome.mite
echo Open a .mite file in VS Code and press Ctrl+F5,
echo or double-click welcome.mite in Explorer.
echo.
pause
exit /b 0

:fail
echo.
echo Installation failed.
pause
exit /b 1
