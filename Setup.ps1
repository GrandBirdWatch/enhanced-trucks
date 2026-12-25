#requires -Version 7.2
[CmdletBinding()]
param([string]$Zig, [string]$Sdk, [string]$Runner, [string]$Game, [switch]$BuildOnly, [switch]$Update)
$ErrorActionPreference = 'Stop'
if ($BuildOnly -and $Runner) { throw 'Choose -BuildOnly or -Runner.' }
if (($Update -or $Game) -and !$Runner) { throw 'Supply -Runner to install or update.' }
$compiler = & "$PSScriptRoot/tools/Zig.ps1" -Zig $Zig
$include = & "$PSScriptRoot/tools/Sdk.ps1" -Sdk $Sdk
& "$PSScriptRoot/build.ps1" -Zig $compiler -Sdk $include
if ($Runner) {
    & "$PSScriptRoot/installer/Install.ps1" -Runner $Runner -Game $Game -Update:$Update
}
