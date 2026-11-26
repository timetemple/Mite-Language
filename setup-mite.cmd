@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "RUNTIME=%ROOT%\mite-runtime"
set "VSIX=%ROOT%\mite-language-0.1.0.vsix"
set "LAUNCHER=%RUNTIME%\mite-run-file.cmd"
set "SETUPPS=%ROOT%\setup-mite.ps1"
set "NOPAUSE="
if /I "%~1"=="/nopause" set "NOPAUSE=1"

echo ============================================
echo  Mite setup - Luau-based interpreter
echo ============================================
echo.

if not exist "%RUNTIME%\mite.exe" (
  echo ERROR: mite.exe not found at %RUNTIME%
  echo Run this script from the folder that contains mite-runtime.
  if not defined NOPAUSE pause
  exit /b 1
)

echo [1/4] Adding Mite to your user PATH...
powershell -NoProfile -Command "$p=[Environment]::GetEnvironmentVariable('Path','User'); $add='%RUNTIME%'; if ($p -notlike ('*'+$add+'*')) { [Environment]::SetEnvironmentVariable('Path', $p+';'+$add, 'User'); Write-Host '      Added.' } else { Write-Host '      Already there.' }"

echo [2/4] Associating .mite files (double-click to run)...
reg add "HKCU\Software\Classes\.mite" /ve /d "MiteScript" /f >nul
reg add "HKCU\Software\Classes\MiteScript" /ve /d "Mite Script" /f >nul
reg add "HKCU\Software\Classes\MiteScript\DefaultIcon" /ve /d "\"%RUNTIME%\mite.exe\",0" /f >nul
reg add "HKCU\Software\Classes\MiteScript\shell\open\command" /ve /d "\"%LAUNCHER%\" \"%%1\"" /f >nul
echo      Done.

echo [3/4] Installing the VS Code extension...
set "CODECMD=%LOCALAPPDATA%\Programs\Microsoft VS Code\bin\code.cmd"
if exist "%CODECMD%" (
  if exist "%VSIX%" (
    call "%CODECMD%" --install-extension "%VSIX%" --force >nul 2>&1
    echo      Installed.
  ) else (
    echo      VSIX not found; skipped.
  )
) else (
  echo      VS Code CLI not found; skipped.
)

echo [4/4] Configuring VS Code for one-click Run...
if exist "%SETUPPS%" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%SETUPPS%" -Runtime "%RUNTIME%"
  if errorlevel 1 (
    echo      Could not update settings.json automatically.
  )
) else (
  echo      setup-mite.ps1 not found; skipped.
)

echo.
echo Setup complete. In VS Code, open a .mite file and press Ctrl+F5
echo or click the ▶ Run Mite button in the status bar.
echo Double-clicking a .mite file in Explorer also runs it.
echo From a NEW terminal you can type: mite "your script.mite"
echo.
if not defined NOPAUSE pause
