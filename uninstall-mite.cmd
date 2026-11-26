@echo off
setlocal EnableExtensions
set "DEST=%LOCALAPPDATA%\Mite"

echo ============================================
echo  Mite Uninstaller
echo ============================================
echo.
echo Removing Mite from %DEST%
echo.

echo Removing Mite from user PATH...
powershell -NoProfile -Command "$p=[Environment]::GetEnvironmentVariable('Path','User'); $add='%DEST%'; if ($p) { $parts=$p -split ';'; $keep=@(); foreach ($x in $parts) { if ($x -and $x -ne $add) { $keep += $x } }; [Environment]::SetEnvironmentVariable('Path', ($keep -join ';'), 'User') }"

echo Removing .mite file association...
reg delete "HKCU\Software\Classes\.mite" /f >nul 2>&1
reg delete "HKCU\Software\Classes\MiteScript" /f >nul 2>&1

if exist "%DEST%\uninstall-mite.ps1" (
  echo Cleaning VS Code settings...
  powershell -NoProfile -ExecutionPolicy Bypass -File "%DEST%\uninstall-mite.ps1"
)

echo Removing VS Code extension...
set "CODECMD=%LOCALAPPDATA%\Programs\Microsoft VS Code\bin\code.cmd"
if exist "%CODECMD%" call "%CODECMD%" --uninstall-extension mite.mite-language >nul 2>&1

echo.
echo Uninstall complete. You can delete this folder manually:
echo   %DEST%
echo.
pause
