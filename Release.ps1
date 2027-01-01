#requires -Version 7.2
[CmdletBinding()]
param([string]$Zig, [string]$Sdk, [switch]$Draft)
$ErrorActionPreference = 'Stop'
$compiler = & "$PSScriptRoot/tools/Zig.ps1" -Zig $Zig
$include = & "$PSScriptRoot/tools/Sdk.ps1" -Sdk $Sdk
$options = @()
if ($Draft) { $options += '--draft' }
& python -B -X utf8 "$PSScriptRoot/tools/package_release.py" --zig $compiler --sdk $include @options
if ($LASTEXITCODE) { throw 'Build or package verification failed.' }
