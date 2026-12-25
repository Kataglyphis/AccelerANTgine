#requires -Version 7.0
<#
.SYNOPSIS
  Checks the ZIP in GPU_PACKAGE_DIR for a receipt: with the CPU on a clean host, with the GPU on the owner's machine.
.DESCRIPTION
  ANTfrastructure starts it for both, see third_party/ANTfrastructure/docs/gpu-hand-receipts.md#run-the-check-on-your-machine.
  Only the machine with the GPU has a GPU_EVIDENCE_DIR; the profiles and detections of the GPU runs go there.
#>
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Resolve-BuildModule.ps1')
Import-BuildModule @('WindowsGpuPackageCheck.Common')
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).ProviderPath
$cleanHost = Join-Path $PSScriptRoot 'Test-WindowsGpuCleanHost.ps1'

$model = Join-Path $root 'models/deim_dfine_n_coco.onnx'
Invoke-GpuCheckPython 'Cannot fetch the locked model.' @(
    (Join-Path $root 'third_party/ANTfrastructure/linux/scripts/lib/fetch-data-lock.py'), '--lock', (Join-Path $root 'models/models.lock'))
$stage = Expand-GpuPackage
$demo = Get-GpuPackageFile $stage 'AccelerANTgine_demo.exe'

if (-not $env:GPU_EVIDENCE_DIR) {
    & $cleanHost -Executable (Get-GpuPackageFile $stage 'AccelerANTgine.exe')
    & $cleanHost -Executable $demo -PoisonPluginPath -Arguments @('--video-check', '--device', 'cpu')
    & $cleanHost -Executable $demo -Arguments @('--onnx-only', '--model', $model, '--device', 'cpu')
    return
}

Assert-GpuAdapter
$device = $env:GPU_PROVIDER
$index = $env:GPU_DEVICE_INDEX
# The first run names no device, because the package must choose its GPU itself.
$runs = [ordered]@{ onnx = @('--onnx-only'); video = @('--video-check', '--model', $model, '--device', $device) }
foreach ($name in $runs.Keys) {
    $profilePrefix = Join-Path $env:GPU_EVIDENCE_DIR "$name-profile"
    & $cleanHost -Executable $demo -PreserveGpuRuntimePath -Arguments ($runs[$name] + @('--device-id', $index, '--profile', $profilePrefix))
    Assert-GpuProfile "$name-profile"
}
Invoke-GpuCheckPython 'The packaged demo does not detect the same on the GPU as on the CPU.' @(
    (Join-Path $PSScriptRoot 'check_gpu_detector_parity.py'), (Split-Path -Parent $demo), '--device', $device, '--directml-index', $index)
