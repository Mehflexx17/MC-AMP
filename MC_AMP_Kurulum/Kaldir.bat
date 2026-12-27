@echo off
chcp 65001 >nul
setlocal
set "INSTALL_DIR=%LOCALAPPDATA%\MC AMP FX"
echo MC AMP FX kaldiriliyor...
taskkill /F /IM "MC AMP FX.exe" >nul 2>&1
if exist "%INSTALL_DIR%" rmdir /S /Q "%INSTALL_DIR%"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$desk = [Environment]::GetFolderPath('Desktop'); ^
   Remove-Item (Join-Path $desk 'MC AMP FX.lnk') -Force -ErrorAction SilentlyContinue; ^
   $startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'MC AMP FX'; ^
   Remove-Item $startMenu -Recurse -Force -ErrorAction SilentlyContinue;"
echo MC AMP FX basariyla kaldirildi.
pause
