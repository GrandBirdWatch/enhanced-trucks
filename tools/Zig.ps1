param([string]$Zig)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows -or [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -ne 'X64') {
    throw 'Use PowerShell 7.2 or later on Windows x64.'
}
if (-not $Zig) {
    $cache = Join-Path $PSScriptRoot '../build/zig-0.14.1'
    $Zig = Join-Path $cache 'ziglang/zig.exe'
    if (-not (Test-Path -LiteralPath $Zig -PathType Leaf)) {
        & python -m pip install --target $cache --only-binary=:all: --no-deps --require-hashes -r "$PSScriptRoot/../requirements.txt" | Out-Host
        if ($LASTEXITCODE) { throw 'Zig bootstrap failed. You can also pass -Zig with a path to zig.exe.' }
    }
}
$compiler = (Get-Command -Name $Zig -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
if ((& $compiler version) -ne '0.14.1' -or $LASTEXITCODE) { throw 'Expected Zig 0.14.1.' }
$compiler
