@echo off
setlocal
set "APP_EXE=%~dp0release\MC_AMP_Windows_x64\MC AMP.exe"
if not exist "%APP_EXE%" (
    set "APP_EXE=%~dp0build\release\MC_AMP_artefacts\Release\MC AMP.exe"
)
if not exist "%APP_EXE%" (
    set "APP_EXE=%~dp0build\debug\MC_AMP_artefacts\Debug\MC AMP.exe"
)
if exist "%APP_EXE%" (
    start "" "%APP_EXE%"
) else (
    echo MC AMP.exe bulunamadi. Lutfen once build.ps1 ile derleyin.
    pause
)
