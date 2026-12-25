#requires -Version 5.1
[CmdletBinding()]
param([string]$Runner, [string]$Game, [switch]$Update, [switch]$Check)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/Warning.ps1"
function Get-TruckDigest([string]$Path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','')
    } finally { $sha.Dispose() }
}
if (!$Runner) { $Runner = (Read-Host 'VODKA folder containing vodka.exe').Trim().Trim('"') }
if ([string]::IsNullOrWhiteSpace($Runner)) { throw 'Choose your VODKA folder.' }
$root = (Get-Item -LiteralPath $Runner -ErrorAction Stop).FullName
for ($d = Get-Item -LiteralPath $root; $d; $d = $d.Parent) {
    if (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Test-Path -LiteralPath (Join-Path $d.FullName 'game_scarlett_master.exe')) -or
        (Test-Path -LiteralPath (Join-Path $d.FullName 'audio.rpf'))) {
        throw 'Use an external runner outside the game directory and avoid links.'
    }
}
foreach ($file in 'vodka.exe','vise_core.dll','vise-bundle.json') {
    if (!(Test-Path -LiteralPath (Join-Path $root $file) -PathType Leaf)) { throw "Missing $file in $root" }
}
$bundle = Get-Content -LiteralPath (Join-Path $root 'vise-bundle.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($bundle.target_build -ne '1.0.2.1' -or $bundle.platform -ne 'windows-x64' -or
    [version]$bundle.version -lt [version]'0.8.0') { throw 'Expected VISE 0.8.0+ for Windows x64 and GTA VI 1.0.2.1.' }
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
if ($exists -and !$Update) {
    if (!$PSBoundParameters.ContainsKey('Runner')) {
        $Update = (Read-Host "Back up and replace $dest with Enhanced Trucks? [y/N]") -eq 'y'
    }
    if (!$Update) { throw 'Existing file preserved. Use -Update to keep a backup and replace it.' }
}
$id = [guid]::NewGuid().ToString('N')
$stage = "$dest.$id.tmp"
$backup = "$dest.$id.bak"
try {
    [IO.File]::Copy($src,$stage)
    if ((Get-TruckDigest $stage) -ne $expected) { throw 'Copy failed verification.' }
    Install-TruckWarning $plugins.FullName $Game
    if ($exists) {
        [IO.File]::Replace($stage,$dest,$backup)
        Write-Host "Previous plugin saved to $backup"
    } else {
        [IO.File]::Move($stage,$dest)
    }
    if ((Get-TruckDigest $dest) -ne $expected) { throw "Verify the installed file at $dest" }
    Write-Host "Staged $dest"
    Write-Host 'Use F4 > Extensions & Custom Menus > Reload Eligible Plugins when idle. Check the new ready line in vise.log.'
} finally {
    if (Test-Path -LiteralPath $stage -PathType Leaf) { Remove-Item -LiteralPath $stage }
}
