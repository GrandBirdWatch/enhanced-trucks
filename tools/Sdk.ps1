param([string]$Sdk)
$ErrorActionPreference = 'Stop'
if (!$Sdk) {
    $deps = Join-Path $PSScriptRoot '../build/deps'
    $Sdk = Join-Path $deps 'VISE-0.8.0/sdk'
    if (!(Test-Path -LiteralPath $Sdk)) {
        $null = New-Item -ItemType Directory -Path $deps -Force
        $zip = Join-Path $deps 'VISE-0.8.0.zip'
        if (!(Test-Path -LiteralPath $zip)) {
            Invoke-WebRequest 'https://codeload.github.com/letilav0/VISE/zip/refs/tags/v0.8.0' -OutFile $zip
        }
        if ((Get-FileHash -LiteralPath $zip).Hash -ne '49172C0A80F863ADD65114C9DB60C7CF2191FD49D4566105340667D089190379') {
            throw 'Unexpected VISE archive. Check the SDK or pass -Sdk explicitly.'
        }
        Expand-Archive -LiteralPath $zip -DestinationPath $deps
    }
}
(Resolve-Path -LiteralPath $Sdk).Path
