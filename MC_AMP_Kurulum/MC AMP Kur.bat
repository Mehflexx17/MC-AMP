@echo off
chcp 65001 >nul
setlocal
set "INSTALL_DIR=%LOCALAPPDATA%\MC AMP"
echo ============================================
echo   MC AMP v1.2.0 - Windows x64 Kurulum
echo ============================================
echo.
if not exist "%~dp0MC AMP.exe" (
    echo [HATA] MC AMP.exe bu klasorde bulunamadi!
    pause
    exit /b 1
)

echo [1/3] Dosyalar kopyalaniyor: "%INSTALL_DIR%"
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"
copy /Y "%~dp0MC AMP.exe" "%INSTALL_DIR%\MC AMP.exe" >nul
if exist "%~dp0LICENSE" copy /Y "%~dp0LICENSE" "%INSTALL_DIR%\LICENSE" >nul
if exist "%~dp0OKU_BENI.txt" copy /Y "%~dp0OKU_BENI.txt" "%INSTALL_DIR%\OKU_BENI.txt" >nul

echo [2/3] Masaustu ve Baslat Menusu kisayollari olusturuluyor...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ws = New-Object -ComObject WScript.Shell; ^
   $desk = [Environment]::GetFolderPath('Desktop'); ^
   $s1 = $ws.CreateShortcut((Join-Path $desk 'MC AMP.lnk')); ^
   $s1.TargetPath = '%INSTALL_DIR%\MC AMP.exe'; ^
   $s1.WorkingDirectory = '%INSTALL_DIR%'; ^
   $s1.Description = 'MC AMP Gitar Amfisi ve Efekt Islemcisi'; ^
   $s1.Save(); ^
   $startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'MC AMP'; ^
   if (-not (Test-Path $startMenu)) { New-Item -ItemType Directory -Force -Path $startMenu | Out-Null }; ^
   $s2 = $ws.CreateShortcut((Join-Path $startMenu 'MC AMP.lnk')); ^
   $s2.TargetPath = '%INSTALL_DIR%\MC AMP.exe'; ^
   $s2.WorkingDirectory = '%INSTALL_DIR%'; ^
   $s2.Save();"

echo [3/3] Kurulum tamamlandi!
echo.
choice /C EH /M "MC AMP simdi baslatilsin mi? (E=Evet / H=Hayir)"
if errorlevel 2 goto :eof
start "" "%INSTALL_DIR%\MC AMP.exe"
