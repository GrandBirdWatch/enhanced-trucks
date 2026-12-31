# Verify both normal and scalar FFmpeg output. SIMD rounding can vary by CPU.
$warningPath = 'EnhancedTrucks-assets\warning-v1\ramp-warning.wav'
$warningHashes = @(
    '0950932FEF9C050ECB1DC2E4E019CD146DF693F3F96A8BDD89FE38838A6B4C36',
    '2EF985FACFEAFBF8F6505A568C88A36DDD495349B0B4BA3F8004F8A3C32BB3A9'
)
function Test-TruckWarning([string]$Path) {
    return ((Test-Path -LiteralPath $Path -PathType Leaf) -and
            ($warningHashes -contains (Get-TruckDigest $Path)))
}

function Get-TruckTool($Name, $Hash, $Url, $ZipHash, $Work) {
    $existing = Get-Command $Name -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($existing -and (Get-TruckDigest $existing.Source) -eq $Hash) { return $existing.Source }
    $zip = Join-Path $Work "$Name.zip"
    Write-Host "Fetching $Name from $Url"
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $zip
    if ((Get-TruckDigest $zip) -ne $ZipHash) { throw "Unexpected download for $Name" }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    $exe = Join-Path $Work $Name
    try {
        $entry = @($archive.Entries | Where-Object Name -eq $Name)
        if ($entry.Count -ne 1) { throw "No unique $Name in downloaded ZIP." }
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry[0], $exe)
    } finally { $archive.Dispose() }
    if ((Get-TruckDigest $exe) -ne $Hash) { throw "Unexpected executable for $Name" }
    return $exe
}

function New-TruckWarning([string]$Game, [string]$Work) {
    if (!$Game -and $native) {
        $pointer = Join-Path $root 'larp-game-dir.txt'
        if (Test-Path -LiteralPath $pointer -PathType Leaf) {
            $candidate = ([string](Get-Content -LiteralPath $pointer -Encoding UTF8 -First 1)).Trim().Trim('"')
            if ($candidate -match '^[a-zA-Z]:[\\/]' -and
                (Test-Path -LiteralPath (Join-Path $candidate 'audio.rpf') -PathType Leaf)) {
                $Game = $candidate
            }
        }
    }
    if (!$Game -and !$native -and !$tequila) {
        $process = Get-CimInstance Win32_Process -Filter "name='vodka.exe'" -ErrorAction SilentlyContinue |
            Where-Object { $_.ExecutablePath -eq (Join-Path $root 'vodka.exe') } | Select-Object -First 1
        if ($process.CommandLine -match '\brun\s+"?([^"]+?)[\\/]game_scarlett_master\.exe\b') {
            $Game = $Matches[1]
        }
    }
    if (!$Game) { $Game = (Read-Host 'GTA VI folder containing audio.rpf (read only)').Trim().Trim('"') }
    $audio = Join-Path $Game 'audio.rpf'
    if (!(Test-Path -LiteralPath $audio -PathType Leaf) -or
        !(Test-Path -LiteralPath (Join-Path $Game 'game_scarlett_master.exe') -PathType Leaf)) {
        throw 'Expected the GTA VI 1.0.2.1 folder with audio.rpf.'
    }
    if ($Work -eq $package) { throw 'Use Install.bat to prepare the local audio workspace.' }
    $rpf = Get-TruckTool 'vicerpf.exe' '1B663C494F79DCD6601F110A5987C1A7F8E1A8598DEE1C7EA6F8DEEBA5344347' `
        'https://github.com/0x000NULL/vicerpf/releases/download/v0.4.0/vicerpf-v0.4.0-windows-x64.zip' `
        '6A3161DFE80466B796E583E94589DCA2A98610C4BB42EF494FCF3DF600CA86FA' $Work
    $ffmpeg = Get-TruckTool 'ffmpeg.exe' '2CE797A0F88D7F067180338FB227F7B1928EA727BD9A4D7A1D022F7C52AF71A3' `
        'https://github.com/GyanD/codexffmpeg/releases/download/7.1/ffmpeg-7.1-essentials_build.zip' `
        'FA7D4D7E795DB0E2503F49F105F46ED5852386F0CFDD819899BE3B65EBDE24FC' $Work
    $bank = 'distant_alleyways_reverse_beeps.awc'
    $names = Join-Path $Work 'names.txt'
    Set-Content -LiteralPath $names -Value $bank -Encoding ascii
    & $rpf convert "$audio/sfx/core.ambience.waveloaded.rpf/$bank" --names $names -o $Work | Out-Host
    if ($LASTEXITCODE) { throw 'Could not read the reversing sound bank.' }
    $clip = @(Get-ChildItem -LiteralPath $Work -File -Recurse -Filter '000_019ccc3f.opus')
    if ($clip.Count -ne 1) { throw 'Missing reversing sound.' }
    $wav = Join-Path $Work 'ramp-warning.wav'
    $fx = 'highpass=f=750,lowpass=f=2600,volume=1.25,afade=t=in:d=0.018,afade=t=out:st=1.36:d=0.04'
    $flags = @()
    foreach ($attempt in 1,2) {
        & $ffmpeg -v error -nostdin @flags -ss 30.89 -i $clip[0].FullName -t 1.4 -af $fx -ac 1 -ar 24000 -y $wav
        if (!$LASTEXITCODE -and (Test-TruckWarning $wav)) { return $wav }
        $flags = @('-cpuflags','0')
    }
    throw 'Reversing sound checksum mismatch. The plugin was not changed.'
}

function Install-TruckWarning([string]$PluginsDir, [string]$Game, [switch]$Check) {
    $assets = Join-Path $PluginsDir 'EnhancedTrucks-assets'
    $target = Join-Path $PluginsDir $warningPath
    $versionDir = Split-Path -Parent $target
    foreach ($entry in $assets,$versionDir,$target) {
        if ((Test-Path -LiteralPath $entry) -and
            ((Get-Item -LiteralPath $entry -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Unexpected link at $entry"
        }
    }
    if (Test-TruckWarning $target) { return }
    if (Test-Path -LiteralPath $target) { throw "Unexpected ramp-warning.wav preserved at $target" }
    if ($Check) { throw 'Missing ramp-warning.wav' }
    $legacy = Join-Path $PluginsDir 'MuleRamp-assets\ramp-warning.wav'
    if (Test-TruckWarning $legacy) {
        $source = $legacy
    } else {
        # Discovery has finished. Give conversion tools a private home and no report path.
        $savedEnv = @{}
        try {
            foreach ($key in 'APPDATA','LOCALAPPDATA','USERPROFILE','HOME','FFREPORT') {
                $savedEnv[$key] = [Environment]::GetEnvironmentVariable($key)
                $value = if ($key -ne 'FFREPORT') { $Workspace }
                [Environment]::SetEnvironmentVariable($key, $value, 'Process')
            }
            $source = New-TruckWarning $Game $Workspace
        } finally {
            foreach ($key in $savedEnv.Keys) {
                [Environment]::SetEnvironmentVariable($key, $savedEnv[$key], 'Process')
            }
        }
    }
    $stage = Join-Path $stageDir "Warning-$id.tmp"
    try {
        [IO.File]::Copy($source,$stage)
        if (!(Test-TruckWarning $stage)) { throw 'Sound copy verification failed.' }
        $null = [IO.Directory]::CreateDirectory($versionDir)
        [IO.File]::Move($stage,$target)
        Write-Host "Verified reversing sound at $target"
    } finally {
        if (Test-TruckWarning $stage) { [IO.File]::Delete($stage) }
    }
}
