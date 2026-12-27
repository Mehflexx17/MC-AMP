param([string]$BuildDir = "$PSScriptRoot/build/release")
$ErrorActionPreference = "Stop"
$artifacts = Join-Path $BuildDir "MC_AMP_FX_artefacts/Release"
$app = Get-Item -LiteralPath "$artifacts/Standalone/MC AMP FX.exe"
$plugin = Get-Item -LiteralPath "$artifacts/VST3/MC AMP FX.vst3"
$binary = Get-Item -LiteralPath "$($plugin.FullName)/Contents/x86_64-win/MC AMP FX.vst3"
$version = $app.VersionInfo.FileVersion
if ($version -notmatch '^\d+\.\d+\.\d+$' -or $binary.VersionInfo.FileVersion -ne $version) {
    throw "Standalone and VST3 must have matching release versions."
}
$root = New-Item -ItemType Directory -Force -Path "$PSScriptRoot/release_new"
$target = Join-Path $root.FullName "v$version"
if (Test-Path -LiteralPath $target) { throw "Release already exists at $target" }
$stage = New-Item -ItemType Directory -Path (Join-Path $root.FullName ([guid]::NewGuid().ToString()))
Copy-Item -LiteralPath $app.FullName,$plugin.FullName -Destination $stage.FullName -Recurse
foreach ($name in "Baslat.bat","Kaldir.bat","MC AMP Kur.bat","LICENSE","OKU_BENI.txt") {
    Copy-Item -LiteralPath "$PSScriptRoot/MC_AMP_Kurulum/$name" -Destination $stage.FullName
}
Rename-Item -LiteralPath $stage.FullName -NewName "v$version"
Write-Output $target
