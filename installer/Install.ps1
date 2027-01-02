#requires -Version 5.1
[CmdletBinding()]
param([string]$Runner, [string]$Workspace, [string]$Game, [switch]$Update, [switch]$Check, [switch]$Uninstall)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
. "$PSScriptRoot/Session.ps1"
. "$PSScriptRoot/Warning.ps1"
function Get-TruckDigest([string]$Path) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','')
    } finally { $sha.Dispose() }
}
if ($Check -and $Uninstall) { throw 'Choose one operation.' }
if (!$Runner) { throw 'Select and confirm a launcher using Install.bat or Uninstall.bat.' }
$root = (Get-Item -LiteralPath $Runner -ErrorAction Stop).FullName
for ($d = Get-Item -LiteralPath $root; $d; $d = $d.Parent) {
    # Downloads can contain a loose EXE alongside a separate launcher archive.
    $exeHere = Test-Path -LiteralPath (Join-Path $d.FullName 'game_scarlett_master.exe')
    if (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        ($exeHere -and ($d.FullName -eq $root -or
            (Test-Path -LiteralPath (Join-Path $d.FullName 'common.rpf')) -or
            (Test-Path -LiteralPath (Join-Path $d.FullName 'data.rpf')))) -or
        (Test-Path -LiteralPath (Join-Path $d.FullName 'audio.rpf'))) {
        throw 'Use an external runner outside the game directory and avoid links.'
    }
}
$tequila = Test-Path -LiteralPath (Join-Path $root 'tequila.exe') -PathType Leaf
if ($tequila -and (Split-Path -Leaf $root) -ieq 'native' -and
    (Test-Path -LiteralPath (Join-Path (Split-Path -Parent $root) 'tequila.exe') -PathType Leaf)) {
    throw 'Choose the Tequila root above native.'
}
$candidates = @('vodka-continued.exe','vodka-continued-znver5.exe','vodka.exe','vodka-znver5.exe','larp.exe','larp-znver5.exe' |
    Where-Object { Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf })
if ($tequila) { $candidates += 'tequila.exe' }
if ((Split-Path -Leaf $root) -ieq 'bin' -and
    ((Test-Path -LiteralPath (Join-Path (Split-Path -Parent $root) 'larp.exe') -PathType Leaf) -or
     (Test-Path -LiteralPath (Join-Path (Split-Path -Parent $root) 'larp-znver5.exe') -PathType Leaf))) {
    throw 'LMB uses the root larp.exe. Select its folder, not the stale bin folder.'
}
if (!$candidates.Count) { throw 'No supported launcher found.' }
if ($candidates.Count -gt 1 -and (Test-TruckRunning $root)) {
    $active = Find-TruckSession $root
    $launcher = Split-Path -Leaf $active.Path
    if ($launcher -notin $candidates) { throw 'Ambiguous launcher folder.' }
} else {
    # A launcher can ship standard and znver5 executables sharing one plugin directory.
    $families = @($candidates | ForEach-Object { ($_ -split '[-.]')[0] } | Sort-Object -Unique)
    if ($families.Count -ne 1) { throw 'Ambiguous launcher folder.' }
    $launcher = $candidates[0]
}
$tequila = $launcher -eq 'tequila.exe'
$native = $launcher -like 'larp*.exe'
$files = @('vise_core.dll','vise-bundle.json','xinput1_4.dll')
if ($tequila -and (Test-Path -LiteralPath (Join-Path $root 'native'))) {
    $child = Get-Item -LiteralPath (Join-Path $root 'native') -Force
    if (!$child.PSIsContainer -or ($child.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Expected a regular native directory.'
    }
    if (Test-Path -LiteralPath (Join-Path $root 'native\tequila.exe')) { $files += 'native\tequila.exe' }
    $files += 'tequila.exe'
} elseif ($native) { $files += @($launcher,'larp_runtime.dll') } else { $files += $launcher }
foreach ($file in $files) {
    $path = Join-Path $root $file
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $file in $root" }
    if ((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Refusing linked runner file: $path"
    }
}
$bundle = Get-Content -LiteralPath (Join-Path $root 'vise-bundle.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($bundle.target_build -ne '1.0.2.1' -or $bundle.platform -ne 'windows-x64') {
    throw 'Expected a Windows x64 VISE installation for GTA VI 1.0.2.1.'
}
$plugins = Get-Item -LiteralPath (Join-Path $root 'plugins') -Force
if (!$plugins.PSIsContainer -or ($plugins.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Expected a regular plugins directory.'
}
$dest = Join-Path $plugins.FullName 'EnhancedTrucks.asi'
$package = Split-Path -Parent $PSScriptRoot
for ($dir = Get-Item -LiteralPath $package -Force; $dir; $dir = $dir.Parent) {
    if (($dir.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        [IO.File]::Exists((Join-Path $dir.FullName 'vise_core.dll')) -or
        [IO.File]::Exists((Join-Path $dir.FullName 'audio.rpf')) -or
        ([IO.File]::Exists((Join-Path $dir.FullName 'common.rpf')) -and
         [IO.File]::Exists((Join-Path $dir.FullName 'data.rpf')))) {
        throw 'Extract the mod to an unlinked folder outside the game and launcher.'
    }
}
if ($Workspace) {
    $scratch = Get-Item -LiteralPath $Workspace -Force
    Assert-TruckPath $scratch.FullName
    if (!$scratch.PSIsContainer -or $scratch.Parent.FullName -ne $package -or
        $scratch.Name -notmatch '^Work-[a-z0-9_]+$') { throw 'Invalid package work folder.' }
    $Workspace = $scratch.FullName
} else { $Workspace = $package }
$backups = Join-Path $package 'Backups'
function Assert-TruckBackups {
    if (!(Test-Path -LiteralPath $backups)) { $null = [IO.Directory]::CreateDirectory($backups) }
    Assert-TruckPath $backups
    if (![IO.Directory]::Exists($backups)) { throw 'Invalid Backups folder in extracted mod.' }
}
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
$helper = Join-Path $PSScriptRoot 'Deactivate.dll'
if ($src -eq (Join-Path $package 'build/EnhancedTrucks.asi')) {
    $helper = Join-Path $package 'build/Deactivate.dll'
    $off = Get-TruckDigest $helper
} else {
    $off = (Get-Content -LiteralPath "$helper.sha256" -Raw).Trim()
    if ($off -notmatch '^[a-f0-9]{64}$' -or (Get-TruckDigest $helper) -ne $off) { throw 'Uninstall helper checksum mismatch.' }
}
$version = (Get-Content -LiteralPath "$package/VERSION" -Raw).Trim()
$legacy = Join-Path $plugins.FullName 'MuleRamp.asi'
$pluginStem = 'EnhancedTrucks'
# The public 0.9.63 installer wrote no receipt and could retain either ASI name.
$public063 = '45174DA8D4BCF6C8B7E41A277ACA0613FA5A324C5FFB8A9A718D869E85458837'
$assets = Join-Path $plugins.FullName 'EnhancedTrucks-assets'
$receipt = Join-Path $assets 'install.json'
$oldTequila = 'D1EF91BBFB2C1328CA1CD198ECD17F2BFA26E6A20F8A4390305DF581325F1EBF'
$newTequila = '1067AFE8030B47DE92EF836E2897635EB11C7BBFBE992FDEF9841835BBBB6EC9'
$saved = Join-Path $plugins.FullName 'MuleRamp.tequila4.asi.bak'
$legacyAudio = $false
$knownSource = $false
$migrateWorkshop = $false
if ((Test-Path -LiteralPath $legacy) -or ($tequila -and (Test-Path -LiteralPath $saved))) {
    if (Test-Path -LiteralPath $legacy) { Assert-TruckPath $legacy }
    if (Test-Path -LiteralPath $saved) { Assert-TruckPath $saved }
    $installed = if ([IO.File]::Exists($legacy)) { Get-TruckDigest $legacy }
    if (Test-Path -LiteralPath $dest) { throw 'Existing MuleRamp.asi preserved. Both truck plugins are present.' }
    $pluginStem = 'MuleRamp'
    $dest = $legacy
    if ($installed -and $installed -notin @($oldTequila,$newTequila) -and !(Test-Path -LiteralPath $saved)) {
        if ($tequila -and (Test-Path -LiteralPath $receipt -PathType Leaf)) {
            Assert-TruckPath $assets
            Assert-TruckPath $receipt
            $priorInstall = Get-Content -LiteralPath $receipt -Raw -Encoding UTF8 | ConvertFrom-Json
            $legacyAudio = $priorInstall.product -ceq 'EnhancedTrucks/1' -and $priorInstall.plugin -eq $installed -and $priorInstall.legacyAudio -eq $true
        }
        if ($installed -ne $public063 -and !(Test-Path -LiteralPath $receipt -PathType Leaf)) {
            throw 'Existing MuleRamp.asi preserved. Unknown truck plugin.'
        }
    } else {
        if (!$tequila -or
            ($installed -and $installed -notin @($oldTequila,$newTequila) -and !(Test-Path -LiteralPath $receipt -PathType Leaf)) -or
            ((Test-Path -LiteralPath $saved) -and (Get-TruckDigest $saved) -ne $oldTequila)) {
            throw 'Existing MuleRamp.asi preserved. Unknown or conflicting truck plugin.'
        }
        $knownSource = $installed -eq $oldTequila
        $legacyAudio = $true
        $migrateWorkshop = !$Uninstall -and $installed -in @($oldTequila,$newTequila)
    }
}
$wave = Join-Path $plugins.FullName $warningPath
$waveDir = Split-Path -Parent $wave
if ($legacyAudio) {
    $wave = Join-Path $plugins.FullName 'MuleRamp-assets\ramp-warning.wav'
    $waveDir = Split-Path -Parent $wave
}
$logPath = Join-Path $root 'vise.log'
# A known integrated plugin may be replaced only once the other owner is present.
# Never install SprayGate or replace its files from this package.
function Assert-WorkshopOwner {
    # The last integrated freight build needs the migrated catalogue as well.
    $freight = !$Uninstall -and $exists -and
        (Get-TruckDigest $dest) -eq '2F0FD675C3B81F5AB9108EF6C8800AAA6D522F2CF69B7178295D2E4BBAEBCAE6'
    if (!$migrateWorkshop -and !$freight) { return }
    $owner = Join-Path $plugins.FullName 'SprayGate.asi'
    if (Test-Path -LiteralPath $owner) { Assert-TruckPath $owner }
    $verified = if ([IO.File]::Exists($owner)) { Get-TruckDigest $owner }
    if ($verified -eq '0BD93C6A56DE19D2D12DF2017D2023249B78E0A886E66CFE88944BB0B0AB11B9') {
        $ownerVersion = '0.36.1'
    } elseif ($verified -eq 'B2BFF0F2994C9F058EE20F169BD6B834D6F12F53E44C2812C7F6D3FB58B9F5FE') {
        $ownerVersion = '0.36.0'
    } elseif (!$freight -and $verified -eq '23ACDDBF1BB07AC21632C8D12494AA6F90FF44E80E68B41DD1065080944D2ACB') {
        $ownerVersion = '0.35.5'
    } else {
        throw 'Existing truck plugin preserved. Install the matching SprayGate 0.36.0 or 0.36.1 before migrating the integrated workshop.'
    }
    if ($liveInstall) {
        $pluginStem = 'SprayGate'
        if ((Get-TruckShadow).Hash -ne $verified -or !(Get-TruckLog).Contains("SprayGate $ownerVersion ready:")) {
            throw 'Existing truck plugin preserved. SprayGate is not active in this session.'
        }
    }
}
function Assert-TruckFiles {
    foreach ($path in $dest,$assets,$waveDir,$wave,$receipt) {
        if (Test-Path -LiteralPath $path) { Assert-TruckPath $path }
    }
    if (($dest -ne $legacy -and (Test-Path -LiteralPath $legacy)) -or
        ($dest -eq $legacy -and (Test-Path -LiteralPath (Join-Path $plugins.FullName 'EnhancedTrucks.asi')))) {
        throw 'Conflicting truck plugin detected.'
    }
}
Assert-TruckFiles
$exists = Test-Path -LiteralPath $dest -PathType Leaf
if ($Check) {
    if (!$exists -or (Get-TruckDigest $dest) -ne $expected) { throw 'Enhanced Trucks is missing or differs from this package.' }
    Write-Host 'Installation files verified.'
    return
}
$liveInstall = Test-TruckRunning $root
$session = $null
if ($liveInstall) {
    $session = Find-TruckSession $root
    $gameExe = if ($tequila) { 'native\tequila.exe' } else { $launcher }
    if ($session.Path -ne (Join-Path $root $gameExe)) { throw 'Unexpected game process.' }
    $null = Get-TruckLog
    $before = Get-TruckShadow
} else {
    Write-Host "[VISE] Offline setup for $launcher"
    $before = [pscustomobject]@{Number=-1;Hash=''}
}
Assert-WorkshopOwner
$owned = Test-Path -LiteralPath $receipt -PathType Leaf
if ($owned) {
    $record = Get-Content -LiteralPath $receipt -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($record.product -cne 'EnhancedTrucks/1' -or $record.plugin -notmatch '^[a-f0-9]{64}$' -or
        $record.ownsAudio -isnot [bool] -or
        ($record.audio -notin $warningHashes -and ($record.audio -cne 'native' -or $record.ownsAudio))) { throw 'Unknown installation record preserved.' }
    $recordDigest = Get-TruckDigest $receipt
}
if ($exists) {
    $old = Get-TruckDigest $dest
    $recognized = (!$legacyAudio -and $old -eq $public063) -or ($knownSource -and $old -eq $oldTequila)
    if (($owned -and $old -ne $record.plugin) -or (!$owned -and (!$recognized -or $Uninstall))) {
        throw 'Unknown or modified plugin preserved.'
    }
    if ($liveInstall -and $before.Hash -ne $old) { throw 'Active plugin differs from the installed file. No changes made.' }
    if (!$Uninstall -and $old -eq $expected) {
        if ($liveInstall -and !(Get-TruckLog).Contains("Enhanced Trucks $version ready.")) { throw 'Installation exists but registration is unconfirmed.' }
        Write-Host 'Enhanced Trucks is already installed.'
        return
    }
} else {
    if ($before.Hash -and $before.Hash -ne $off) { throw 'A previous plugin is still active. Existing resources preserved.' }
    if ($Uninstall -and !$owned) { Write-Host 'Enhanced Trucks is already uninstalled.'; return }
}
$id = [guid]::NewGuid().ToString('N')
# Windows requires same-volume files for the final atomic replacement.
$localSwap = [IO.Path]::GetPathRoot($Workspace) -eq [IO.Path]::GetPathRoot($dest)
$stageDir = if ($localSwap) { $Workspace } else { $plugins.FullName }
$stage = Join-Path $stageDir "Truck-$id.tmp"
$newReceipt = Join-Path $stageDir "Receipt-$id.tmp"
$oldReceipt = Join-Path $stageDir "Receipt-$id.bak"
if ($exists) { Assert-TruckBackups }
$backup = if ($localSwap) { Join-Path $backups "$pluginStem.$id.bak" } else { "$dest.$id.bak" }
$hadAssets = Test-Path -LiteralPath $assets
function Remove-TruckAssets($Record) {
    Assert-TruckFiles
    if ($Record.ownsAudio -and (Test-Path -LiteralPath $wave -PathType Leaf) -and
        (Get-TruckDigest $wave) -eq $Record.audio) { [IO.File]::Delete($wave) }
    if ($owned -and (Get-TruckDigest $receipt) -eq $recordDigest) { [IO.File]::Delete($receipt) }
    foreach ($dir in $waveDir,$assets) {
        if (($dir -eq $waveDir -and !$Record.ownsWaveDir) -or ($dir -eq $assets -and !$Record.ownsAssets)) { continue }
        if ([IO.Directory]::Exists($dir) -and ![IO.Directory]::GetFileSystemEntries($dir).Length) {
            [IO.Directory]::Delete($dir,$false)
        }
    }
}
if ($Uninstall -and !$exists) {
    if ($liveInstall -and $before.Hash -ne $off) { throw 'Cannot confirm previous unload. Files preserved.' }
    Remove-TruckAssets $record
    Write-Host 'Enhanced Trucks uninstalled.'
    return
}
$payload = if ($Uninstall) { $helper } else { $src }
$target = if ($Uninstall) { $off } else { $expected }
$marker = if ($Uninstall) { 'Enhanced Trucks inactive (no callbacks).' } else { "Enhanced Trucks $version ready." }
$swapped = $false
try {
    if (!$Uninstall -or $liveInstall) {
        [IO.File]::Copy($payload,$stage)
        if ((Get-TruckDigest $stage) -ne $target) { throw 'Copy failed verification.' }
    }
    if (!$Uninstall) {
        Assert-TruckFiles
        $null = [IO.Directory]::CreateDirectory($assets)
        $previousAudio = if ($owned) { $record.audio } else { 'native' }
        $new = [ordered]@{
            product='EnhancedTrucks/1'; plugin=$expected; audio=$previousAudio
            legacyAudio=$legacyAudio
            ownsAudio=(!$legacyAudio -and $owned -and $record.ownsAudio)
            ownsAssets=(!$hadAssets -or ($owned -and $record.ownsAssets))
            ownsWaveDir=(!$legacyAudio -and $owned -and $record.ownsWaveDir)
        }
        [IO.File]::WriteAllText($newReceipt,($new | ConvertTo-Json))
    }
    Assert-TruckFiles
    if ($liveInstall) {
        $prior = Get-TruckLog
        $now = Get-TruckShadow
    } else {
        Assert-TruckOffline
        $now = $before
    }
    if ($now.Number -ne $before.Number -or $now.Hash -ne $before.Hash -or
        ($exists -and (Get-TruckDigest $dest) -ne $old) -or
        ($owned -and (Get-TruckDigest $receipt) -ne $recordDigest) -or
        (!$owned -and (Test-Path -LiteralPath $receipt))) { throw 'Installation changed during staging.' }
    if (!$Uninstall -and $exists) {
        Assert-TruckBackups
        $previous = Join-Path $backups "$pluginStem.asi.$($old.Substring(0,16)).bak"
        if (Test-Path -LiteralPath $previous) { Assert-TruckPath $previous }
        else { [IO.File]::Copy($dest,$previous) }
        if ((Get-TruckDigest $previous) -ne $old) { throw 'Backup failed verification. Existing plugin preserved.' }
        Write-Host "Verified previous plugin in $previous"
    }
    if (!$liveInstall) { Assert-TruckOffline }
    if ($Uninstall -and !$liveInstall) {
        [IO.File]::Move($dest,$backup)
        try {
            if ((Get-TruckDigest $backup) -ne $old) { throw 'Plugin changed while uninstalling.' }
            Remove-TruckAssets $record
        } catch {
            if (![IO.File]::Exists($dest)) { [IO.File]::Move($backup,$dest) }
            throw
        }
        [IO.File]::Delete($backup)
        Write-Host 'Enhanced Trucks uninstalled (offline).'
        return
    }
    Assert-WorkshopOwner
    if ($exists) { [IO.File]::Replace($stage,$dest,$backup) }
    else { [IO.File]::Move($stage,$dest) }
    $swapped = $true
    if ($liveInstall) {
        Write-Host "[VISE] Verifying Enhanced Trucks in the running game"
        Wait-TruckSwitch $before $target $prior $marker
    }
    Assert-TruckFiles
    if ((Get-TruckDigest $dest) -ne $target) { throw 'Plugin changed after staging.' }
    if ($Uninstall) {
        [IO.File]::Delete($dest)
        Remove-TruckAssets $record
        Write-Host 'Enhanced Trucks uninstalled.'
    } else {
        if ($owned) { [IO.File]::Replace($newReceipt,$receipt,$oldReceipt) }
        else { [IO.File]::Move($newReceipt,$receipt) }
        Write-Host 'Enhanced Trucks installed.'
    }
    if ($exists -and (Get-TruckDigest $backup) -eq $old) { [IO.File]::Delete($backup) }
    if (!$Uninstall -and $owned -and (Get-TruckDigest $oldReceipt) -eq $recordDigest) { [IO.File]::Delete($oldReceipt) }
} catch {
    if ($swapped -and (Test-Path -LiteralPath $dest -PathType Leaf) -and (Get-TruckDigest $dest) -eq $target) {
        Assert-TruckFiles
        $live = if ($liveInstall) { Get-TruckShadow } else { $before }
        if ($exists -and (Get-TruckDigest $backup) -eq $old) {
            [IO.File]::Replace($backup,$dest,$stage)
            Write-Warning 'Previous plugin file restored. Session status unconfirmed.'
        } elseif (!$exists -and $live.Number -eq $before.Number) {
            [IO.File]::Delete($dest)
            if (!$owned -and $new) {
                [IO.File]::Delete($newReceipt)
                Remove-TruckAssets $new
            }
        } elseif (!$exists -and $live.Hash -eq $target -and (Test-Path -LiteralPath $newReceipt)) {
            [IO.File]::Move($newReceipt,$receipt)
        }
    }
    throw
} finally {
    foreach ($temp in $stage,$newReceipt) {
        if (Test-Path -LiteralPath $temp -PathType Leaf) { [IO.File]::Delete($temp) }
    }
}
