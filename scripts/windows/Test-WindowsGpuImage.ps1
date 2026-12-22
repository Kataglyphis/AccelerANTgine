#requires -Version 7.0
<#
.SYNOPSIS
  Checks the chain ONNX Runtime inputs for a future Windows x64 GPU package.
.DESCRIPTION
  This is an image preflight, not a build, installer proof or GPU execution test.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('nvidia', 'amd')][string]$Variant,
    [Parameter(Mandatory)][string]$OnnxRoot,
    [Parameter(Mandatory)][string]$WheelDir,
    [ValidateSet('amd64', 'x64', 'arm64')][string]$TargetArch = 'amd64'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ($TargetArch -eq 'arm64') { throw 'Windows ARM GPU packages are excluded from the build matrix.' }

. (Join-Path $PSScriptRoot 'Resolve-BuildModule.ps1')
Import-BuildModule @('WindowsOrtGpu.Common')
$null = Assert-ChainOrtGpuRuntime -Provider ($Variant -eq 'nvidia' ? 'cuda' : 'directml') -OnnxRoot $OnnxRoot -WheelDir $WheelDir
Write-Host "Windows x64 $Variant ORT input preflight passed. Provider execution and finished packages remain unverified."
