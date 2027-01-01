param(
    [string]$Sdk = "$PSScriptRoot\build\deps\VISE-0.8.0\sdk",
    [string]$Zig = 'zig'
)
$ErrorActionPreference = 'Stop'
$Sdk = (Resolve-Path -LiteralPath $Sdk).Path
$include = Join-Path $Sdk 'include'
foreach ($header in 'vise.h','vise_natives.hpp') {
    if (!(Test-Path -LiteralPath "$include\$header")) { throw "Missing VISE SDK header $include\$header" }
}
Push-Location $PSScriptRoot
try {
    $flags = @('c++','-std=c++17','-fno-rtti','-fno-exceptions','-Wall','-Wextra','-I',$include)
    New-Item -ItemType Directory -Force -Path build | Out-Null
    & $Zig @flags -O1 tests\vise.cpp -o build\vise-test.exe
    if ($LASTEXITCODE) { throw 'VISE test compilation failed' }
    & .\build\vise-test.exe
    if ($LASTEXITCODE) { throw 'VISE tests failed' }
    $pluginFlags = $flags
    $core = Join-Path $Sdk '..\core\include'
    if (!(Test-Path -LiteralPath "$core\vise\game_ui.hpp")) { throw 'Enhanced Trucks needs core/include alongside sdk from VISE 0.8.0 source.' }
    $pluginFlags += @('-I',$core)
    & $Zig @pluginFlags -O1 tests\transport-switch.cpp -luser32 -o build\TransportSwitchTest.exe
    if ($LASTEXITCODE) { throw 'VT switch test compilation failed' }
    & .\build\TransportSwitchTest.exe
    if ($LASTEXITCODE) { throw 'VT switch tests failed' }
    foreach ($test in 'shop-tab','shop-workshop','shop-parts','shop-observe','shop-width','shop-trim','shop-engine') {
        & $Zig @pluginFlags -O1 "tests\$test.cpp" -o "build\$test.exe"
        if ($LASTEXITCODE) { throw "$test compilation failed" }
        & ".\build\$test.exe"
        if ($LASTEXITCODE) { throw "$test failed" }
    }
    & $Zig @pluginFlags -O1 tests\offline.cpp -o build\offline.exe
    if ($LASTEXITCODE) { throw 'Enhanced Trucks test compilation failed' }
    & .\build\offline.exe
    if ($LASTEXITCODE) { throw 'Enhanced Trucks tests failed' }

    $sources = @('src\EnhancedTrucks.cpp','transport\TransportMission.cpp')
    # Link only the used sections of VISE's BuckMe transaction implementation.
    $menu = Join-Path $Sdk '..\plugins\vise-menu\src'
    $runtime = Join-Path $menu 'scarlett_runtime.cpp'
    if (!(Test-Path -LiteralPath $runtime)) { throw 'Enhanced Trucks requires plugins/vise-menu/src from VISE 0.8.0.' }
    $bankFlags = @('c++','-std=c++20','-fms-extensions','-fno-rtti','-ffunction-sections','-fdata-sections','-O2','-I',$include,'-I',$core,'-I',$menu)
    & $Zig @bankFlags -c $runtime -o build\vi-bank.obj
    if ($LASTEXITCODE) { throw 'VISE bank transaction compilation failed' }
    & $Zig @bankFlags -c transport\BuckMe.cpp -o build\BuckMe.obj
    if ($LASTEXITCODE) { throw 'BuckMe adapter compilation failed' }
    $sources += @('build\vi-bank.obj','build\BuckMe.obj')
    $pluginFlags += '-Wl,--gc-sections'
    & $Zig @pluginFlags -O2 -shared @sources -luser32 -lxinput1_4 -s -o build\EnhancedTrucks.dll
    if ($LASTEXITCODE) { throw 'Enhanced Trucks plugin compilation failed' }
    Copy-Item -LiteralPath build\EnhancedTrucks.dll -Destination build\EnhancedTrucks.asi -Force
    & $Zig @flags -Os -shared installer\Deactivate.cpp -s -o build\Deactivate.dll
    if ($LASTEXITCODE) { throw 'Uninstall helper compilation failed' }
    Get-FileHash -LiteralPath build\EnhancedTrucks.asi
} finally {
    Pop-Location
}
