@echo off
chcp 65001 >nul
setlocal
set "INSTALL_DIR=%LOCALAPPDATA%\MC AMP FX"
echo ============================================
echo   MC AMP FX v2.2.0 - Windows x64 Kurulum
echo ============================================
echo.
if not exist "%~dp0MC AMP FX.exe" (
    echo [HATA] MC AMP FX.exe bu klasorde bulunamadi!
    pause
    exit /b 1
)

echo [1/3] Dosyalar kopyalaniyor: "%INSTALL_DIR%"
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"
copy /Y "%~dp0MC AMP FX.exe" "%INSTALL_DIR%\MC AMP FX.exe" >nul
if exist "%~dp0MC AMP FX.vst3" (
    xcopy /E /I /Y "%~dp0MC AMP FX.vst3" "%INSTALL_DIR%\MC AMP FX.vst3" >nul
    if exist "%CommonProgramFiles%\VST3" xcopy /E /I /Y "%~dp0MC AMP FX.vst3" "%CommonProgramFiles%\VST3\MC AMP FX.vst3" >nul 2>&1
)
if exist "%~dp0LICENSE" copy /Y "%~dp0LICENSE" "%INSTALL_DIR%\LICENSE" >nul
if exist "%~dp0OKU_BENI.txt" copy /Y "%~dp0OKU_BENI.txt" "%INSTALL_DIR%\OKU_BENI.txt" >nul

echo [2/3] Masaustu ve Baslat Menusu kisayollari olusturuluyor...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ws = New-Object -ComObject WScript.Shell; ^
   $desk = [Environment]::GetFolderPath('Desktop'); ^
   $s1 = $ws.CreateShortcut((Join-Path $desk 'MC AMP FX.lnk')); ^
   $s1.TargetPath = '%INSTALL_DIR%\MC AMP FX.exe'; ^
   $s1.WorkingDirectory = '%INSTALL_DIR%'; ^
   $s1.Description = 'MC AMP FX Gitar Amfisi ve Efekt Islemcisi'; ^
   $s1.Save(); ^
   $startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'MC AMP FX'; ^
   if (-not (Test-Path $startMenu)) { New-Item -ItemType Directory -Force -Path $startMenu | Out-Null }; ^
   $s2 = $ws.CreateShortcut((Join-Path $startMenu 'MC AMP FX.lnk')); ^
   $s2.TargetPath = '%INSTALL_DIR%\MC AMP FX.exe'; ^
   $s2.WorkingDirectory = '%INSTALL_DIR%'; ^
   $s2.Save();"

echo [3/3] Kurulum tamamlandi!
echo.
choice /C EH /M "MC AMP FX simdi baslatilsin mi? (E=Evet / H=Hayir)"
if errorlevel 2 goto :eof
start "" "%INSTALL_DIR%\MC AMP FX.exe"
