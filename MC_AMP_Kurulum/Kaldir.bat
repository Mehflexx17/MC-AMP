@echo off
chcp 65001 >nul
setlocal
set "INSTALL_DIR=%LOCALAPPDATA%\MC AMP"
echo MC AMP kaldiriliyor...
taskkill /F /IM "MC AMP.exe" >nul 2>&1
if exist "%INSTALL_DIR%" rmdir /S /Q "%INSTALL_DIR%"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$desk = [Environment]::GetFolderPath('Desktop'); ^
   Remove-Item (Join-Path $desk 'MC AMP.lnk') -Force -ErrorAction SilentlyContinue; ^
   $startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'MC AMP'; ^
   Remove-Item $startMenu -Recurse -Force -ErrorAction SilentlyContinue;"
echo MC AMP basariyla kaldirildi.
pause
