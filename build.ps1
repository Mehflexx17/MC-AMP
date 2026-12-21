param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug",
    [switch]$RunTests
)

$ErrorActionPreference = "Stop"

$msvc = "$env:LOCALAPPDATA\DevTools\msvc"
$vcVer = (Get-ChildItem "$msvc\VC\Tools\MSVC" | Select-Object -First 1).Name
$sdkVer = (Get-ChildItem "$msvc\Windows Kits\10\Include" | Select-Object -First 1).Name

$env:PATH = "$env:LOCALAPPDATA\DevTools\mingw64\bin;" + $env:PATH
$env:INCLUDE = "$msvc\VC\Tools\MSVC\$vcVer\include;$msvc\Windows Kits\10\Include\$sdkVer\ucrt;$msvc\Windows Kits\10\Include\$sdkVer\um;$msvc\Windows Kits\10\Include\$sdkVer\shared;$msvc\Windows Kits\10\Include\$sdkVer\winrt;$msvc\Windows Kits\10\Include\$sdkVer\cppwinrt"
$env:LIB = "$msvc\VC\Tools\MSVC\$vcVer\lib\x64;$msvc\Windows Kits\10\Lib\$sdkVer\ucrt\x64;$msvc\Windows Kits\10\Lib\$sdkVer\um\x64"

$buildDir = "build/$($Config.ToLower())"

$cmakeArgs = @(
    "-S", ".",
    "-B", $buildDir,
    "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=$Config",
    "-DCMAKE_C_COMPILER=clang-cl",
    "-DCMAKE_CXX_COMPILER=clang-cl",
    "-DCMAKE_LINKER=lld-link",
    "-DCMAKE_RC_COMPILER=llvm-rc",
    "-DCMAKE_MT=llvm-mt",
    "-DCMAKE_CXX_FLAGS=/EHsc"
)

& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $buildDir -j 8
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($RunTests) {
    ctest --test-dir $buildDir --output-on-failure -V
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
