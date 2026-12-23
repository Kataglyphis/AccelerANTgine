#requires -Version 7.0
<#
.SYNOPSIS
  Verifies a Windows x64 GPU candidate against its chain runtime and finished installers.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('nvidia', 'amd')][string]$Variant,
    [Parameter(Mandatory)][string]$OnnxRoot,
    [Parameter(Mandatory)][string]$WheelDir,
    [Parameter(Mandatory)][string]$Bundle,
    [Parameter(Mandatory)][string]$PackageDir,
    [string]$MsixPath = ''
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'Resolve-BuildModule.ps1')
Import-BuildModule @('WindowsMsiLicense.Common', 'WindowsPackageBinary.Common', 'WindowsOrtGpu.Common')

function Assert-LockedDemoModel {
    $repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
    & python -I (Join-Path $repo 'third_party/ANTfrastructure/shared/python/verify_locked_files.py') `
        --root $Bundle --directory (Join-Path $Bundle 'bin/models') --lock (Join-Path $repo 'models/models.lock')
    if ($LASTEXITCODE -ne 0) { throw 'Staged demo model and notices do not match models.lock.' }
}

$licenses = Join-Path $Bundle 'licenses\onnxruntime'
$runtimeProof = @{ Provider = ($Variant -eq 'nvidia' ? 'cuda' : 'directml'); OnnxRoot = $OnnxRoot; WheelDir = $WheelDir
    Bundle = (Join-Path $Bundle 'bin'); LicenseDirectory = $licenses }

# Re-prove the source immediately before comparing the bytes shipped to users.
Assert-LockedDemoModel
$sources = [string[]]@(Assert-ChainOrtGpuRuntime @runtimeProof)
Assert-PackageOrtFamily -Path $Bundle -Directory 'bin' -Name @($sources | Split-Path -Leaf)
$zips = @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.zip' -File)
$msis = @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.msi' -File)
if ($zips.Count -ne 1 -or $msis.Count -ne 1 -or @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.exe' -File).Count) {
    throw 'GPU candidates require exactly one ZIP and MSI and no unverified NSIS installer.'
}
$pluginDir = Join-Path $Bundle 'lib\gstreamer-1.0'
$plugins = @(Get-ChildItem -LiteralPath $pluginDir -File -ErrorAction Stop)
if ($plugins.Count -eq 0) { throw "GPU bundle has no GStreamer plugins: $pluginDir" }
$payload = @{}
foreach ($source in $sources) { $payload["bin/$(Split-Path -Leaf $source)"] = $source }
foreach ($name in 'AccelerANTgine.exe', 'AccelerANTgine_demo.exe', 'AccelerANTgine.dll', 'gst-plugin-scanner.exe',
    'models/deim_dfine_n_coco.onnx', 'models/deim_dfine_n_coco.LICENSE', 'models/deim_dfine_n_coco.NOTICE') {
    $payload["bin/$name"] = Join-Path $Bundle "bin\$name"
}
foreach ($plugin in $plugins) { $payload["lib/gstreamer-1.0/$($plugin.Name)"] = $plugin.FullName }
$msi = @{ Path = $msis[0].FullName; MsiRoot = 'INSTALL_ROOT' }
Assert-PackagePayload -Path $zips[0].FullName -Prefix "$([IO.Path]::GetFileNameWithoutExtension($zips[0].Name))/" -File $payload
Assert-PackagePayload @msi -MsiRootName 'AccelerANTgine' -File $payload
Assert-PackageLicenses @msi -Text @{ 'licenses/onnxruntime' = $licenses }
if ($MsixPath) {
    # The MSIX has the content of bin at its root.
    $flat = @{}
    foreach ($name in $payload.Keys) { $flat[$name -creplace '^bin/', ''] = $payload[$name] }
    Assert-PackagePayload -Path $MsixPath -File $flat
}
# The source wheel might have changed while packages were being checked.
$null = Assert-ChainOrtGpuRuntime @runtimeProof
Assert-LockedDemoModel
Write-Host "Windows x64 $Variant GPU package bytes verified; GPU execution remains unverified."
