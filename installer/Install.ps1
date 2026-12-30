#requires -Version 5.1
[CmdletBinding()]
param([string]$Runner, [string]$Game, [switch]$Update, [switch]$Check)
$ErrorActionPreference = 'Stop'
function Get-TruckRunnerProcess([string]$Folder, [string]$Exe) {
    Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq (Join-Path $Folder $Exe) }
}
. "$PSScriptRoot/Warning.ps1"
function Get-TruckDigest([string]$Path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','')
    } finally { $sha.Dispose() }
}
if (!$Runner) { $Runner = (Read-Host 'External VISE folder containing vodka.exe or native LMB larp.exe').Trim().Trim('"') }
if ([string]::IsNullOrWhiteSpace($Runner)) { throw 'Choose your VODKA or LMB folder.' }
$root = (Get-Item -LiteralPath $Runner -ErrorAction Stop).FullName
for ($d = Get-Item -LiteralPath $root; $d; $d = $d.Parent) {
    if (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Test-Path -LiteralPath (Join-Path $d.FullName 'game_scarlett_master.exe')) -or
        (Test-Path -LiteralPath (Join-Path $d.FullName 'audio.rpf'))) {
        throw 'Use an external runner outside the game directory and avoid links.'
    }
}
$vodka = Test-Path -LiteralPath (Join-Path $root 'vodka.exe') -PathType Leaf
$native = Test-Path -LiteralPath (Join-Path $root 'larp.exe') -PathType Leaf
if ((Split-Path -Leaf $root) -ieq 'bin' -and
    (Test-Path -LiteralPath (Join-Path (Split-Path -Parent $root) 'larp.exe') -PathType Leaf)) {
    throw 'LMB uses the root larp.exe. Select its folder, not the stale bin folder.'
}
if (!$vodka -and !$native) { throw "Missing vodka.exe or larp.exe in $root" }
if ($vodka -and $native) { throw "Ambiguous runner folder containing both executables: $root" }
$files = @('vise_core.dll','vise-bundle.json','xinput1_4.dll')
if ($native) { $files += @('larp.exe','larp_runtime.dll') } else { $files += 'vodka.exe' }
foreach ($file in $files) {
    $path = Join-Path $root $file
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $file in $root" }
    if ((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Refusing linked runner file: $path"
    }
}
$bundle = Get-Content -LiteralPath (Join-Path $root 'vise-bundle.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($bundle.target_build -ne '1.0.2.1' -or $bundle.platform -ne 'windows-x64' -or
    [version]$bundle.version -lt [version]'0.8.0') { throw 'Expected VISE 0.8.0+ for Windows x64 and GTA VI 1.0.2.1.' }
if ($native -and [version]$bundle.version -lt [version]'1.1.0') {
    throw 'Native LMB 0.9.1 requires the VISE 1.1.0+ runner integration.'
}
$plugins = Get-Item -LiteralPath (Join-Path $root 'plugins') -Force
if (!$plugins.PSIsContainer -or ($plugins.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Expected a regular plugins directory.'
}
$dest = Join-Path $plugins.FullName 'EnhancedTrucks.asi'
$package = Split-Path -Parent $PSScriptRoot
$src = Join-Path $package 'plugins/EnhancedTrucks.asi'
if (Test-Path -LiteralPath (Join-Path $package 'src/EnhancedTrucks.cpp') -PathType Leaf) {
    $src = Join-Path $package 'build/EnhancedTrucks.asi'
    $expected = (Get-TruckDigest $src)
} else {
    $expected = (Get-Content -LiteralPath "$src.sha256" -Raw).Trim()
    if ($expected -notmatch '^[a-f0-9]{64}$' -or (Get-TruckDigest $src) -ne $expected) {
        throw 'Package checksum mismatch. Extract a fresh ZIP.'
    }
}
$legacy = Join-Path $plugins.FullName 'MuleRamp.asi'
$hasLegacy = Test-Path -LiteralPath $legacy
if ($hasLegacy -and (Test-Path -LiteralPath $dest)) {
    throw 'Both plugin names are present. Check vise.log and retain only the active plugin path before updating.'
}
# VISE hot reload identifies the loaded plugin by its original path.
if ($hasLegacy) { $dest = $legacy }
$exists = Test-Path -LiteralPath $dest
if ($exists) {
    $file = Get-Item -LiteralPath $dest -Force
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a regular file at $dest"
    }
    if ((Get-TruckDigest $dest) -eq $expected) {
        Install-TruckWarning $plugins.FullName $Game -Check:$Check
        Write-Host 'File verified on disk. Check the active version in vise.log.'; return }
}
if ($Check) { throw 'Enhanced Trucks is missing or differs from this package.' }
if ($exists) {
    # Never switch a resident plugin via a global reload. Only update a path
    # watched by this instance of VISE. A stale log cannot prove that it is.
    $exe = if ($native) { 'larp.exe' } else { 'vodka.exe' }
    $process = @(Get-TruckRunnerProcess $root $exe)
    $log = Get-Item -LiteralPath (Join-Path $root 'vise.log') -ErrorAction SilentlyContinue
    $watch = $false
    if ($process.Count -eq 1 -and $log -and $log.LastWriteTime -ge $process[0].StartTime -and
        !($log.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
        ($process[0].Modules.FileName -contains (Join-Path $root 'vise_core.dll'))) {
        $boot = $false
        foreach ($line in Get-Content -LiteralPath $log.FullName -Encoding UTF8) {
            if ($line -match 'vise_core bootstrap started.*\broot=(.+)$') {
                $boot = $Matches[1].Trim() -eq $root
                $watch = $false
            } elseif ($boot -and $line -match 'loaded config .*enable_plugin_watch=') {
                $watch = $line -match '\benable_plugin_watch=true\b'
            } elseif ($line -match 'vise_core shutdown') {
                $watch = $false
                $boot = $false
            }
        }
    }
    if (!$watch) { throw 'Existing file preserved. No active VISE plugin watcher verified for this runner.' }
}
if ($exists -and !$Update) {
    if (!$PSBoundParameters.ContainsKey('Runner')) {
        $Update = (Read-Host "Back up and replace $dest with Enhanced Trucks? [y/N]") -eq 'y'
    }
    if (!$Update) { throw 'Existing file preserved. Use -Update to keep a backup and replace it.' }
}
$originalDigest = if ($exists) { Get-TruckDigest $dest }
$id = [guid]::NewGuid().ToString('N')
$stage = "$dest.$id.tmp"
$backup = "$dest.$id.bak"
try {
    [IO.File]::Copy($src,$stage)
    if ((Get-TruckDigest $stage) -ne $expected) { throw 'Copy failed verification.' }
    Install-TruckWarning $plugins.FullName $Game
    if ($exists) {
        $now = @(Get-TruckRunnerProcess $root $exe)
        if ($now.Count -ne 1 -or $process[0].Id -ne $now[0].Id -or
            $process[0].StartTime -ne $now[0].StartTime -or
            (Get-TruckDigest $dest) -ne $originalDigest) {
            throw 'Runner or plugin changed during staging. Existing file preserved.'
        }
        [IO.File]::Replace($stage,$dest,$backup)
        Write-Host "Previous plugin saved to $backup"
    } else {
        [IO.File]::Move($stage,$dest)
    }
    if ((Get-TruckDigest $dest) -ne $expected) { throw "Verify the installed file at $dest" }
    Write-Host "Staged $dest"
    Write-Host 'Files staged only. Verify the individual ASI, ready line and warning sound in this session of vise.log.'
} finally {
    if (Test-Path -LiteralPath $stage -PathType Leaf) { Remove-Item -LiteralPath $stage }
}
