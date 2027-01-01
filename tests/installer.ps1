# Run only against an extracted player ZIP and disposable mock runners.
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Sandbox)
$ErrorActionPreference = 'Stop'
$base = (New-Item -ItemType Directory -Path (Join-Path $Sandbox ([guid]::NewGuid().ToString('N')))).FullName
# Avoid Windows PowerShell's console-dependent native stdin encoding.
# Send exactly three UTF-8 lines to the same .bat entry points a player runs.
$buttonDriver = Join-Path $base 'button.py'
@'
import os, subprocess, sys
package, button, answer = sys.argv[1:]
assert button in ("Install", "Uninstall") and answer in ("Y", "N")
data = ("M\r\n" + os.environ["ET_ROOT"] + "\r\n" + answer + "\r\n").encode("utf-8")
result = subprocess.run([os.environ["ComSpec"], "/d", "/c", button + ".bat", "--plain"],
                        cwd=package, input=data, timeout=120)
sys.exit(result.returncode)
'@ | Set-Content -LiteralPath $buttonDriver -Encoding ASCII
function Invoke-TestButton([string]$Button, [string]$Answer) {
    & "$Package/setup/python/python.exe" -I -B -X utf8 $buttonDriver $Package $Button $Answer
}
$install = Join-Path $Package 'installer/Install.ps1'
$originalInstaller = [IO.File]::ReadAllBytes($install)
$warning = Join-Path $Package 'installer/Warning.ps1'
$original = [IO.File]::ReadAllBytes($warning)
$gameFolder = (New-Item -ItemType Directory -Path "$base/Mock GTA VI").FullName
# A loose EXE in Downloads must not turn all its subfolders into game folders.
New-Item -ItemType File -Path "$base/game_scarlett_master.exe","$Sandbox/game_scarlett_master.exe" | Out-Null
New-Item -ItemType File -Path "$gameFolder/game_scarlett_master.exe","$gameFolder/audio.rpf" | Out-Null
$env:APPDATA = "$base/AppData"
$env:ET_CHILD = $null
New-Item -ItemType Directory -Path "$env:APPDATA/app.tequila.launcher","$env:APPDATA/app.skuza.vodka" | Out-Null
# Limit scanning to the temporary launchers, leaving selection and confirmation intact.
$discovery = Join-Path $Package 'setup/launcher.py'
$originalDiscovery = [IO.File]::ReadAllBytes($discovery)
[IO.File]::AppendAllText($discovery, "`ndef _locations(): return [(Path(os.environ['ET_ROOT']), 0)]`n")
function Expect-Refusal([scriptblock]$Action,[string]$Text) {
    try { & $Action } catch {
        if ($_.Exception.Message -like "*$Text*") { return }
        throw
    }
    throw "Expected refusal: $Text"
}
function Write-FixtureLog([string]$Enabled) {
    @("[INFO] vise_core bootstrap started; root=$testRoot",
      "[INFO] loaded config from 'vise.ini': enable_plugin_watch=$Enabled") |
        Set-Content -LiteralPath "$testRoot/vise.log" -Encoding UTF8
}
function Get-FixtureHash($Path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','') }
    finally { $sha.Dispose() }
}
$fixture = Join-Path $base 'clip.wav'
Set-Content -LiteralPath $fixture -Value 'short test clip'
$hash = Get-FixtureHash $fixture
$previousPlugin = Join-Path $base 'previous.asi'
Set-Content -LiteralPath $previousPlugin -Value 'previous public build'
$previousHash = Get-FixtureHash $previousPlugin
$script = [IO.File]::ReadAllText($warning).Replace('0950932FEF9C050ECB1DC2E4E019CD146DF693F3F96A8BDD89FE38838A6B4C36',$hash)
$script += @'

if ($env:ET_CHILD) {
    $childPath = $env:ET_CHILD
    $testRoot = $env:ET_ROOT
    $testExe = Split-Path -Leaf $childPath
    $fixture = $env:ET_CLIP
}
function Find-TruckGame { return 'fixture' }
function New-TruckWarning($Game, $Work) {
    if ($env:ET_CHILD -and $Workspace -ne $package) {
        if ((Split-Path -Parent $Work) -ne $package -or $env:TEMP -ne $Work -or $env:TMP -ne $Work -or
            $env:APPDATA -ne $Work -or $env:LOCALAPPDATA -ne $Work -or $env:USERPROFILE -ne $Work -or $env:FFREPORT) {
            throw 'Audio tools or scratch files outside this mod'
        }
        [IO.File]::WriteAllText((Join-Path $Work 'fake-tool-output'), 'test')
    }
    return $fixture
}
function Get-TruckProcesses {
    if ($env:ET_OFFLINE) { return }
    $core = [pscustomobject]@{FileName=(Join-Path $testRoot 'vise_core.dll')}
    $modules = @($core)
    foreach ($copy in Get-ChildItem -LiteralPath "$testRoot/plugins/.vise-hot" -File) {
        $modules += [pscustomobject]@{FileName=$copy.FullName}
    }
    if ($testExe -eq 'tequila.exe') {
        [pscustomobject]@{Path=(Join-Path $testRoot $testExe);Id=111;StartTime=[datetime]'2001-01-01';Modules=@($core)}
    }
    [pscustomobject]@{Path=$childPath;Id=112;StartTime=[datetime]'2001-01-01';Modules=$modules}
}
function Start-Sleep([int]$Milliseconds) {
    if ($simulateTimeout) { throw 'Mock timeout' }
    $n = 1 + @(Get-ChildItem -LiteralPath "$testRoot/plugins/.vise-hot" -File).Count
    [IO.File]::Copy($dest,"$testRoot/plugins/.vise-hot/$pluginStem.$n.112.asi")
    $event = if ((Get-TruckDigest $dest) -eq $off) { 'Enhanced Trucks inactive (no callbacks).' } else { "Enhanced Trucks $version ready." }
    Add-Content -LiteralPath "$testRoot/vise.log" -Encoding UTF8 -Value @("[INFO] reloaded plugin '$pluginStem.asi'",$event)
}
'@
[IO.File]::WriteAllText($warning,$script)
try {
    # Stand in for the old release binary only in the temporary test package.
    $body = [IO.File]::ReadAllText($install).Replace('45174DA8D4BCF6C8B7E41A277ACA0613FA5A324C5FFB8A9A718D869E85458837',$previousHash)
    [IO.File]::WriteAllText($install,$body)
    foreach ($testExe in 'tequila.exe','larp.exe','vodka.exe','vodka-continued.exe','vodka-continued-znver5.exe','vodka-znver5.exe','larp-znver5.exe') {
        $testRoot = Join-Path $base "Test $testExe"
        $folder = "$testRoot/plugins"
        $asi = "$folder/EnhancedTrucks.asi"
        $audio = "$folder/EnhancedTrucks-assets/warning-v1/ramp-warning.wav"
        $childPath = Join-Path $testRoot $testExe
        New-Item -ItemType Directory -Path "$folder/.vise-hot" | Out-Null
        New-Item -ItemType File -Path $childPath,"$testRoot/vise_core.dll","$testRoot/xinput1_4.dll" | Out-Null
        Set-Content "$folder/other.asi" 'other'
        Set-Content "$testRoot/MuleRamp.ini" 'keep'
        $bundle = @{version='custom-release';platform='windows-x64';target_build='1.0.2.1'}
        if ($testExe -eq 'tequila.exe') {
            $childPath = Join-Path $testRoot 'native\tequila.exe'
            New-Item -ItemType File -Path $childPath -Force | Out-Null
            Expect-Refusal { & $install -Runner "$testRoot/native" } 'root above native'
        } elseif ($testExe -like 'larp*.exe') {
            New-Item -ItemType File -Path "$testRoot/larp_runtime.dll" | Out-Null
            New-Item -ItemType Directory -Path "$testRoot/bin/plugins" | Out-Null
            Expect-Refusal { & $install -Runner "$testRoot/bin" } 'root larp.exe'
        } elseif ($testExe -eq 'vodka.exe') { $bundle.Remove('version') }
        $bundle | ConvertTo-Json | Set-Content "$testRoot/vise-bundle.json"
        Set-Content "$testRoot/audio.rpf" 'mock'
        Expect-Refusal { & $install } 'Select and confirm'
        Expect-Refusal { & $install -Runner $testRoot } 'external runner'
        Remove-Item -LiteralPath "$testRoot/audio.rpf"
        Set-Content "$base/common.rpf" 'mock'
        Expect-Refusal { & $install -Runner $testRoot } 'external runner'
        Remove-Item -LiteralPath "$base/common.rpf"
        Set-Content "$testRoot/game_scarlett_master.exe" 'mock'
        Expect-Refusal { & $install -Runner $testRoot } 'external runner'
        Remove-Item -LiteralPath "$testRoot/game_scarlett_master.exe"
        Write-FixtureLog 'false'
        Expect-Refusal { & $install -Runner $testRoot } 'No active VISE'
        Write-FixtureLog 'true'
        Add-Content "$testRoot/vise.log" -Value 'vise_core bootstrap started; root=wrong' -Encoding UTF8
        Expect-Refusal { & $install -Runner $testRoot } 'No active VISE'
        Write-FixtureLog 'true'
        Set-Content "$folder/MuleRamp.asi" 'integrated'
        Expect-Refusal { & $install -Runner $testRoot } 'MuleRamp.asi preserved'
        if ((Get-Content "$folder/MuleRamp.asi") -ne 'integrated') { throw 'Wrong plugin modified' }
        Remove-Item -LiteralPath "$folder/MuleRamp.asi"
        foreach ($config in 'app.tequila.launcher','app.skuza.vodka') {
            $conf = "$env:APPDATA/$config/launcher-config.json"
            if (Test-Path -LiteralPath $conf) { Remove-Item -LiteralPath $conf }
        }
        $env:USERPROFILE = (New-Item -ItemType Directory -Path "$testRoot/Outside").FullName
        $env:LOCALAPPDATA = $base
        $env:ET_CHILD = $childPath
        $env:ET_ROOT = $testRoot
        $env:ET_CLIP = $fixture
        if ($testExe -like 'larp*.exe') {
            Set-Content "$testRoot/larp-game-dir.txt" $gameFolder -Encoding UTF8
        } else {
            $app = if ($testExe -eq 'tequila.exe') {'app.tequila.launcher'} else {'app.skuza.vodka'}
            @{paths=@{larpExe=(Join-Path $testRoot $testExe);gameDir=$gameFolder}} |
                ConvertTo-Json | Set-Content "$env:APPDATA/$app/launcher-config.json" -Encoding UTF8
        }
        function Invoke-PlayerButton([string]$Button) {
            $lines = @(Invoke-TestButton $Button 'Y')
            if ($LASTEXITCODE -or !($lines -match 'DONE')) { throw "Button $Button failed. $lines" }
            if ((Get-ChildItem -LiteralPath $env:USERPROFILE -Force) -or !(Test-Path "$Package/Install.log") -or (Get-ChildItem $Package -Filter 'Work-*') -or
                (Get-ChildItem $folder -Filter '*.bak') -or (Get-ChildItem $folder -Filter '*.tmp')) {
                throw 'Unexpected workspace, log or backup location'
            }
        }
        $env:ET_OFFLINE = '1'
        Remove-Item -LiteralPath "$testRoot/vise.log"
        if ($testExe -in 'larp.exe','vodka.exe','vodka-continued.exe') {
            New-Item -ItemType File -Path "$testRoot/$([IO.Path]::GetFileNameWithoutExtension($testExe))-znver5.exe" | Out-Null
        }
        $cancel = @(Invoke-TestButton 'Install' 'N')
        if (!$LASTEXITCODE -or !($cancel -match 'Confirm ') -or !($cancel -match 'Cancelled\. No changes made\.') -or (Test-Path $asi)) { throw "No install consent: $cancel" }
        Invoke-PlayerButton 'Install'
        $cancel = @(Invoke-TestButton 'Uninstall' 'N')
        if (!$LASTEXITCODE -or !($cancel -match 'Confirm ') -or !($cancel -match 'Cancelled\. No changes made\.') -or !(Test-Path $asi)) { throw "No uninstall consent: $cancel" }
        Invoke-PlayerButton 'Install'
        & $install -Runner $testRoot -Check
        Invoke-PlayerButton 'Uninstall'
        Invoke-PlayerButton 'Uninstall'
        if ((Test-Path $asi) -or (Test-Path "$folder/EnhancedTrucks-assets")) { throw 'Offline uninstall failed' }
        Invoke-PlayerButton 'Install'
        & $install -Runner $testRoot -Uninstall
        Write-Host "PASS $testExe offline without game, VISE log or prior installation"
        $env:ET_OFFLINE = $null
        Write-FixtureLog 'true'
        $writer = [IO.File]::Open("$testRoot/vise.log", 'Open', 'Write', 'ReadWrite')
        try {
            $simulateTimeout = $true
            Expect-Refusal { & $install -Runner $testRoot } 'Mock timeout'
        } finally { $writer.Dispose() }
        $simulateTimeout = $false
        if ((Test-Path $asi) -or (Test-Path "$folder/EnhancedTrucks-assets")) { throw 'Failed install left resources' }
        Invoke-PlayerButton 'Install'
        & $install -Runner $testRoot -Check
        & $install -Runner $testRoot
        if ((Get-FixtureHash $audio) -ne $hash -or (Test-Path "$testRoot/native/plugins")) { throw 'Wrong resource' }
        $simulateTimeout = $true
        Expect-Refusal { & $install -Runner $testRoot -Uninstall } 'Mock timeout'
        $simulateTimeout = $false
        & $install -Runner $testRoot -Check
        Invoke-PlayerButton 'Uninstall'
        $env:ET_CHILD = $null
        & $install -Runner $testRoot -Uninstall
        if ((Test-Path $asi) -or (Test-Path "$folder/EnhancedTrucks-assets")) { throw 'Incomplete uninstall' }
        & $install -Runner $testRoot
        [IO.File]::Move($asi,"$asi.save")
        Set-Content $asi 'changed'
        Expect-Refusal { & $install -Runner $testRoot -Uninstall } 'modified plugin preserved'
        if ((Get-Content $asi) -ne 'changed') { throw 'Modified ASI removed' }
        Remove-Item -LiteralPath $asi
        [IO.File]::Move("$asi.save",$asi)
        Set-Content $audio 'custom'
        Expect-Refusal { & $install -Runner $testRoot -Check } 'Unexpected ramp-warning.wav'
        & $install -Runner $testRoot -Uninstall
        if ((Get-Content $audio) -ne 'custom' -or (Get-Content "$folder/other.asi") -ne 'other' -or
            (Get-Content "$testRoot/MuleRamp.ini") -ne 'keep' -or (Test-Path $asi)) { throw 'Ownership failure' }
        if (Get-ChildItem $folder -Filter '*.bak') { throw 'Redundant backups' }
        Write-Host "PASS $testExe discovery, fresh install, repeated install, timeout, uninstall, reinstall, modified files and ownership"
        Remove-Item -LiteralPath $audio
        $env:ET_CHILD = $childPath
        foreach ($offline in $true,$false) {
            $env:ET_OFFLINE = if ($offline) { '1' } else { $null }
            $oldPath = if ($offline) { $asi } else { "$folder/MuleRamp.asi" }
            [IO.File]::Copy($previousPlugin,$oldPath)
            if (!$offline) { [IO.File]::Copy($oldPath,"$folder/.vise-hot/MuleRamp.1.112.asi") }
            Invoke-PlayerButton 'Install'
            & $install -Runner $testRoot -Check
            if ((Get-FixtureHash "$Package/Backups/$([IO.Path]::GetFileName($oldPath)).$($previousHash.Substring(0,16)).bak") -ne $previousHash -or
                (Get-FixtureHash $oldPath) -ne (Get-FixtureHash "$Package/plugins/EnhancedTrucks.asi")) {
                throw 'Previous standalone version not upgraded in place'
            }
            Invoke-PlayerButton 'Uninstall'
            if (Test-Path -LiteralPath $oldPath) { throw 'Upgraded plugin not removed' }
        }
        $env:ET_CHILD = $null
        Write-Host "PASS $testExe upgrade from receipt-free standalone with both plugin names"
    }
    $bad = Join-Path $base 'Broken'
    Copy-Item -LiteralPath $Package -Destination $bad -Recurse
    Set-Content "$bad/plugins/EnhancedTrucks.asi" 'broken'
    Expect-Refusal { & "$bad/installer/Install.ps1" -Runner $testRoot } 'checksum mismatch'
    Write-Host 'PASS corrupt package refused'
} finally {
    [IO.File]::WriteAllBytes($install,$originalInstaller)
    [IO.File]::WriteAllBytes($discovery,$originalDiscovery)
    [IO.File]::WriteAllBytes($warning,$original)
}
