# Run against an extracted player ZIP and a disposable mock runner.
param([Parameter(Mandatory)][string]$Package, [Parameter(Mandatory)][string]$Sandbox)
$ErrorActionPreference = 'Stop'
$Sandbox = (New-Item -ItemType Directory -Path (Join-Path $Sandbox ([guid]::NewGuid().ToString('N')))).FullName
$install = Join-Path $Package 'installer/Install.ps1'
$runner = Join-Path $Sandbox 'Fake Runner'
$plugins = New-Item -ItemType Directory -Path "$runner/plugins"
$dest = Join-Path $plugins.FullName 'EnhancedTrucks.asi'
function Expect-Refusal([scriptblock]$Action, [string]$Message) {
    try { & $Action } catch {
        if ($_.Exception.Message -like "*$Message*") { return }
        throw
    }
    throw "Expected an error containing $Message"
}
Expect-Refusal { & $install -Runner $runner } 'Missing vodka.exe'
New-Item -ItemType File -Path "$runner/vodka.exe","$runner/vise_core.dll","$runner/xinput1_4.dll","$runner/plugins/other.asi" | Out-Null
$bundle = @{version='0.7.9';platform='windows-x64';target_build='1.0.2.1'}
$bundle | ConvertTo-Json | Set-Content -LiteralPath "$runner/vise-bundle.json"
Expect-Refusal { & $install -Runner $runner } 'Expected VISE'
$bundle.version='0.9.7'
$bundle | ConvertTo-Json | Set-Content -LiteralPath "$runner/vise-bundle.json"
Expect-Refusal { & $install -Runner $runner -Check } 'missing or differs'
# CI needs no game. Use a test digest only in a disposable test copy.
$warning = Join-Path $Package 'installer/Warning.ps1'
$original = [IO.File]::ReadAllBytes($warning)
$folder = New-Item -ItemType Directory -Path "$runner/plugins/MuleRamp-assets"
$fixture = Join-Path $folder.FullName 'ramp-warning.wav'
Set-Content -LiteralPath $fixture -Value 'fixture'
function Get-FixtureHash($Path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','') }
    finally { $sha.Dispose() }
}
$hash = Get-FixtureHash $fixture
$script = [IO.File]::ReadAllText($warning).Replace('0950932FEF9C050ECB1DC2E4E019CD146DF693F3F96A8BDD89FE38838A6B4C36',$hash)
[IO.File]::WriteAllText($warning,$script)
$audio = "$runner/plugins/EnhancedTrucks-assets/warning-v1/ramp-warning.wav"
New-Item -ItemType File -Path "$runner/audio.rpf" | Out-Null
Expect-Refusal { & $install -Runner $runner } 'external runner'
Remove-Item -LiteralPath "$runner/audio.rpf"
& $install -Runner $runner
if ((Get-FixtureHash $audio) -ne $hash) { throw 'Missing sound' }
& $install -Runner $runner -Check
& $install -Runner $runner
if (Get-ChildItem -LiteralPath $plugins.FullName -Filter '*.bak') { throw 'Redundant backup' }
Set-Content -LiteralPath $dest -Value 'older'
Expect-Refusal { & $install -Runner $runner } 'Existing file preserved'
Expect-Refusal { & $install -Runner $runner -Update } 'No active VISE plugin watcher'
# Simulate a running process only inside this disposable package.
$script += @'

function Get-TruckRunnerProcess([string]$Folder, [string]$Exe) {
    [pscustomobject]@{ Id=112; StartTime=[datetime]'2001-01-01'; Modules=@(
        [pscustomobject]@{ FileName=(Join-Path $Folder 'vise_core.dll') }
    ) }
}
'@
[IO.File]::WriteAllText($warning,$script)
function Write-WatcherFixture([string]$Root,[string]$Enabled) {
    @("[INFO] vise_core bootstrap started; root=$Root",
      "[INFO] loaded config from 'vise.ini': enable_plugin_watch=$Enabled") |
        Set-Content -LiteralPath "$Root/vise.log" -Encoding UTF8
}
Write-WatcherFixture $runner 'false'
Expect-Refusal { & $install -Runner $runner -Update } 'No active VISE plugin watcher'
Write-WatcherFixture $runner 'true'
Add-Content -LiteralPath "$runner/vise.log" -Value '[INFO] vise_core bootstrap started; root=C:\another'
Expect-Refusal { & $install -Runner $runner -Update } 'No active VISE plugin watcher'
Write-WatcherFixture $runner 'true'
& $install -Runner $runner -Update
$backup = @(Get-ChildItem -LiteralPath $plugins.FullName -Filter '*.bak')
if ($backup.Count -ne 1 -or (Get-Content -LiteralPath $backup[0].FullName) -ne 'older') { throw 'Backup failed' }
& $install -Runner $runner -Check
$legacy = Join-Path $plugins.FullName 'MuleRamp.asi'
Set-Content -LiteralPath $legacy -Value 'legacy'
Expect-Refusal { & $install -Runner $runner -Update } 'Both plugin names'
[IO.File]::Move($dest,"$dest.saved")
Expect-Refusal { & $install -Runner $runner -Check } 'missing or differs'
Expect-Refusal { & $install -Runner $runner } 'Existing file preserved'
& $install -Runner $runner -Update
$oldBackup = @(Get-ChildItem -LiteralPath $plugins.FullName -Filter 'MuleRamp.asi.*.bak')
if ((Test-Path -LiteralPath $dest) -or !(Test-Path -LiteralPath $legacy) -or $oldBackup.Count -ne 1 -or
    (Get-Content -LiteralPath $oldBackup[0].FullName) -ne 'legacy') { throw 'Hot update did not preserve the original plugin path' }
& $install -Runner $runner -Check
$lmb = Join-Path $Sandbox 'LarpMoreBetter-0.9.1'
New-Item -ItemType Directory -Path "$lmb/bin/plugins","$lmb/plugins/MuleRamp-assets" | Out-Null
New-Item -ItemType File -Path "$lmb/larp.exe","$lmb/larp_runtime.dll","$lmb/xinput1_4.dll","$lmb/vise_core.dll" | Out-Null
Copy-Item -LiteralPath $fixture -Destination "$lmb/plugins/MuleRamp-assets/ramp-warning.wav"
Expect-Refusal { & $install -Runner "$lmb/bin" } 'root larp.exe'
$bundle | ConvertTo-Json | Set-Content -LiteralPath "$lmb/vise-bundle.json"
Expect-Refusal { & $install -Runner $lmb } 'VISE 1.1.0'
$bundle.version = '1.1.0'
$bundle | ConvertTo-Json | Set-Content -LiteralPath "$lmb/vise-bundle.json"
& $install -Runner $lmb
& $install -Runner $lmb -Check
Set-Content -LiteralPath "$lmb/plugins/EnhancedTrucks.asi" -Value 'old'
Write-WatcherFixture $lmb 'true'
& $install -Runner $lmb -Update
& $install -Runner $lmb -Check
if (Get-ChildItem "$lmb/bin/plugins") { throw 'Stale LMB bin modified' }
Write-Host 'PASS native LMB root, stale bin and current VISE watcher checks'
$copy = Join-Path $Sandbox 'Bad package'
Copy-Item -LiteralPath $Package -Destination $copy -Recurse
$install = Join-Path $copy 'installer/Install.ps1'
Set-Content -LiteralPath "$copy/plugins/EnhancedTrucks.asi" -Value 'broken'
Expect-Refusal { & $install -Runner $runner -Update } 'checksum mismatch'
& "$Package/installer/Install.ps1" -Runner $runner -Check
if ((Get-Item -LiteralPath "$runner/plugins/other.asi").Length -ne 0) { throw 'Unrelated file changed' }
Write-Host 'PASS installation, validation, backup, update and corrupt package refusal'

Set-Content -LiteralPath $audio -Value 'bad'
Expect-Refusal { & "$Package/installer/Install.ps1" -Runner $runner -Check } 'Unexpected ramp-warning.wav'
[IO.File]::WriteAllBytes($warning,$original)
Write-Host 'PASS sound migration, modified sound refusal and read-only game directory'
