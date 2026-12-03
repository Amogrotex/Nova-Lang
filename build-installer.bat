@echo off
setlocal EnableExtensions
cd /d "%~dp0"
echo Building the Nova Windows installer...
echo.
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
set "MSYS_BASH=%MSYS2_ROOT%\usr\bin\bash.exe"
if not exist "%MSYS_BASH%" (
  echo ERROR: MSYS2 was not found at "%MSYS2_ROOT%".
  echo Install MSYS2 and the MSYS gcc package, or set MSYS2_ROOT.
  exit /b 1
)
if not defined ISCC (
  if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
)
if not defined ISCC (
  if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
)
if not defined ISCC (
  if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
)
if not defined ISCC (
  for /f "delims=" %%I in ('where ISCC.exe 2^>nul') do if not defined ISCC set "ISCC=%%I"
)
if not defined ISCC (
  echo ERROR: Inno Setup 6 was not found. Install it or set ISCC to its ISCC.exe path.
  exit /b 1
)
if not exist "%ISCC%" (
  echo ERROR: Inno Setup compiler not found at "%ISCC%".
  exit /b 1
)
echo [1/3] Compiling Nova with MSYS2...
set "MSYSTEM=MSYS"
set "CHERE_INVOKING=1"
set "PATH=%MSYS2_ROOT%\usr\bin;%PATH%"
"%MSYS_BASH%" --noprofile --norc ./windows/build.sh
if errorlevel 1 exit /b 1

echo [2/3] Creating the installer...
"%ISCC%" "windows\nova-setup.iss"
if errorlevel 1 exit /b 1

echo [3/3] Creating SHA-256 release checksum...
set "NOVA_OUTPUT=%CD%\installer-output"
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; try { $p=Join-Path $env:NOVA_OUTPUT 'Nova-Setup.exe'; $h=(Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash.ToLowerInvariant(); Set-Content -Encoding ASCII -LiteralPath (Join-Path $env:NOVA_OUTPUT 'Nova-Setup.exe.sha256') -Value ($h + '  Nova-Setup.exe') } catch { Write-Error $_; exit 1 }"
if errorlevel 1 exit /b 1

echo.
echo Done: installer-output\Nova-Setup.exe
echo Checksum: installer-output\Nova-Setup.exe.sha256
echo These files are not published automatically. Test before distributing.
exit /b 0
