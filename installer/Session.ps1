# VISE sessions are identified by the game child and the loaded core, never by
# the launcher UI. Tequila may have two tequila.exe processes using one core.
function Get-TruckProcesses {
    Get-Process -Name tequila,larp,larp-znver5,vodka,vodka-znver5,vodka-continued,vodka-continued-znver5 -ErrorAction SilentlyContinue
}
function Test-TruckRunning([string]$Folder) {
    # When the game is starting or VISE is unavailable, do not assume it is safe to write offline.
    foreach ($p in Get-TruckProcesses) {
        if (!$p.Path) { throw 'Cannot identify a running game. No files changed.' }
        $dir = Split-Path -Parent $p.Path
        if ($dir -eq $Folder -or $dir -eq (Join-Path $Folder 'native')) { return $true }
    }
    return $false
}
function Assert-TruckOffline {
    if (Test-TruckRunning $root) { throw 'The game started during setup. Switch cancelled.' }
}
function Find-TruckSession([string]$Folder) {
    $rows = @(foreach ($p in Get-TruckProcesses) {
        if (!$p.Path) { continue }
        $dir = Split-Path -Parent $p.Path
        $exe = Split-Path -Leaf $p.Path
        if ($exe -eq 'tequila.exe') {
            if ((Split-Path -Leaf $dir) -ne 'native') { continue }
            $dir = Split-Path -Parent $dir
        }
        if ($Folder -and $dir -ne $Folder) { continue }
        if ($p.Modules.FileName -contains (Join-Path $dir 'vise_core.dll')) {
            [pscustomobject]@{Root=$dir; Id=$p.Id; Start=$p.StartTime; Path=$p.Path; Modules=$p.Modules}
        }
    })
    if (!$rows.Count) { throw 'No running game with VISE found. Enter Story Mode first.' }
    if ($rows.Count -eq 1) { return $rows[0] }
    if ($Folder) { throw 'Multiple games share this folder. No changes made.' }
    for ($i=0; $i -lt $rows.Count; $i++) { Write-Host "[$($i+1)] $($rows[$i].Root)" }
    $index = [int](Read-Host 'Choose the running game') - 1
    if ($index -lt 0 -or $index -ge $rows.Count) { throw 'Cancelled.' }
    return $rows[$index]
}
function Assert-TruckPath([string]$Path) {
    $item = Get-Item -LiteralPath $Path -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked path preserved: $Path" }
}
function Get-TruckLog {
    Assert-TruckPath $logPath
    # VISE keeps the log open for writing while the game is running.
    $stream = [IO.File]::Open($logPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try {
        $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::UTF8, $true)
        try { $text = $reader.ReadToEnd() } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
    $last = $text.LastIndexOf('vise_core bootstrap started')
    if ($last -lt 0) { throw 'No VISE session log.' }
    $boot = $text.Substring($last)
    if (($boot -split "\r?\n",2)[0] -notmatch ('root=' + [regex]::Escape($root) + '\s*$') -or
        $boot -match 'vise_core shutdown' -or
        $boot -notmatch 'loaded config [^\r\n]*\benable_plugin_watch=true\b' -or
        $boot -match 'loaded config [^\r\n]*\benable_plugin_watch=false\b' -or
        (Get-Item -LiteralPath $logPath).LastWriteTime -lt $session.Start) {
        throw 'No active VISE plugin watcher verified for this game.'
    }
    return $text
}
function Get-TruckShadow {
    $live = Find-TruckSession $root
    if ($live.Id -ne $session.Id -or $live.Start -ne $session.Start -or $live.Path -ne $session.Path) {
        throw 'Game session changed. Operation stopped.'
    }
    $hot = Join-Path $plugins.FullName '.vise-hot'
    $copies = @(foreach ($m in $live.Modules) {
        if ($m.FileName -match ('\\'+[regex]::Escape($pluginStem)+'\.(\d+)\.'+$live.Id+'\.asi$') -and
            (Split-Path -Parent $m.FileName) -eq $hot) {
            $number = [long]$Matches[1]
            [pscustomobject]@{Number=$number; Path=$m.FileName}
        }
    })
    if (!$copies.Count) { return [pscustomobject]@{Number=-1; Hash=''} }
    # VISE pins old generations which used hooks.
    $top = $copies | Sort-Object Number -Descending | Select-Object -First 1
    Assert-TruckPath $hot
    Assert-TruckPath $top.Path
    return [pscustomobject]@{Number=$top.Number; Hash=(Get-TruckDigest $top.Path)}
}
function Wait-TruckSwitch($Before,[string]$Hash,[string]$LogBefore,[string]$Marker) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 250
        $log = Get-TruckLog
        if (!$log.StartsWith($LogBefore,[StringComparison]::Ordinal)) { throw 'VISE session log changed.' }
        $fresh = $log.Substring($LogBefore.Length)
        if ($fresh -match ('vise_core bootstrap started|native plugin reload failed[^\r\n]*'+[regex]::Escape($pluginStem))) { break }
        if ($fresh.Contains("reloaded plugin '$pluginStem.asi'") -and $fresh.Contains($Marker)) {
            $after = Get-TruckShadow
            if ($after.Number -gt $Before.Number -and $after.Hash -eq $Hash) { return }
        }
    } while ($timer.Elapsed.TotalSeconds -lt 25)
    throw 'VISE did not confirm this switch. No other plugins were reloaded.'
}
function Find-TruckGame {
    $config = if ($tequila) {'app.tequila.launcher'} else {'app.skuza.vodka'}
    $file = Join-Path $env:APPDATA "$config\launcher-config.json"
    if (!$native -and (Test-Path -LiteralPath $file -PathType Leaf)) {
        $paths = (Get-Content -LiteralPath $file -Raw -Encoding UTF8 | ConvertFrom-Json).paths
        if ($paths.larpExe -eq (Join-Path $root $launcher) -and $paths.gameDir) {
            $candidate = $paths.gameDir
            if (Test-Path -LiteralPath (Join-Path $candidate 'audio.rpf') -PathType Leaf) { return $candidate }
        }
    }
    if (!$session) { return }
    $cmd = Get-CimInstance Win32_Process -Filter "ProcessId=$($session.Id)" -ErrorAction SilentlyContinue
    if ($cmd.CommandLine -match '(?i)([A-Z]:\\[^"]*?)\\game_scarlett_master\.exe\b') {
        if (Test-Path -LiteralPath (Join-Path $Matches[1] 'audio.rpf') -PathType Leaf) { return $Matches[1] }
    }
}
