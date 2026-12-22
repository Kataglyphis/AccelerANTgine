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
$names = [string[]]@($sources | Split-Path -Leaf)
Assert-PackageOrtFamily -Path $Bundle -Directory 'bin' -Name $names
$zips = @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.zip' -File)
$msis = @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.msi' -File)
if ($zips.Count -ne 1 -or $msis.Count -ne 1 -or @(Get-ChildItem -LiteralPath $PackageDir -Filter '*.exe' -File).Count) {
    throw 'GPU candidates require exactly one ZIP and MSI and no unverified NSIS installer.'
}
$appNames = @('AccelerANTgine.exe', 'AccelerANTgine_demo.exe', 'AccelerANTgine.dll', 'gst-plugin-scanner.exe')
$appSources = [string[]]@($appNames | ForEach-Object { Join-Path $Bundle "bin\$_" })
$packageNames = [string[]]@($names + $appNames)
$pluginDir = Join-Path $Bundle 'lib\gstreamer-1.0'
$plugins = @(Get-ChildItem -LiteralPath $pluginDir -File -ErrorAction Stop | Sort-Object Name)
if ($plugins.Count -eq 0) { throw "GPU bundle has no GStreamer plugins: $pluginDir" }
$pluginMembers = [string[]]@($plugins | ForEach-Object { "lib/gstreamer-1.0/$($_.Name)" })
$modelNames = @('deim_dfine_n_coco.onnx', 'deim_dfine_n_coco.LICENSE', 'deim_dfine_n_coco.NOTICE')
$modelSources = [string[]]@($modelNames | ForEach-Object { Join-Path $Bundle "bin\models\$_" })
$bundleMembers = [string[]]@(@($packageNames | ForEach-Object { "bin/$_" }) + $pluginMembers + @($modelNames | ForEach-Object { "bin/models/$_" }))
$msixMembers = [string[]]@($packageNames + $pluginMembers + @($modelNames | ForEach-Object { "models/$_" }))
$packageSources = [string[]]@($sources + $appSources + @($plugins | ForEach-Object FullName) + $modelSources)
$prefix = [IO.Path]::GetFileNameWithoutExtension($zips[0].Name)
Assert-PackageOrtFamily -Path $zips[0].FullName -Directory "$prefix/bin" -Name $names
Assert-PackageBinary -Path $zips[0].FullName -Member @($bundleMembers | ForEach-Object { "$prefix/$_" }) -SourcePath $packageSources
Assert-PackageOrtProviderSet -Path $zips[0].FullName -Directory "$prefix/bin" -Expected $names -Label 'ZIP'
$ids = [string[]]@($bundleMembers | ForEach-Object { Get-MsiInstalledFileId -Path $msis[0].FullName -RelativePath $_ -RootDirectoryId 'INSTALL_ROOT' -RootDirectoryName 'AccelerANTgine' })
Assert-PackageOrtFamily -Path $msis[0].FullName -Directory 'bin' -Name $names -RootDirectoryId 'INSTALL_ROOT' -RootDirectoryName 'AccelerANTgine'
Assert-PackageBinary -Path $msis[0].FullName -Member $ids -SourcePath $packageSources
Assert-PackageOrtProviderSet -Path $msis[0].FullName -Directory 'bin' -Expected $names -Label 'MSI' -RootDirectoryId 'INSTALL_ROOT' -RootDirectoryName 'AccelerANTgine'
foreach ($name in 'LICENSE', 'ThirdPartyNotices.txt') {
    $id = Get-MsiInstalledFileId -Path $msis[0].FullName -RelativePath "licenses/onnxruntime/$name" -RootDirectoryId 'INSTALL_ROOT' -RootDirectoryName 'AccelerANTgine'
    Assert-PackageLicense -Path $msis[0].FullName -Pattern $id -LicensePath (Join-Path $licenses $name)
}
if ($MsixPath) {
    Assert-PackageOrtFamily -Path $MsixPath -Name $names
    Assert-PackageBinary -Path $MsixPath -Member $msixMembers -SourcePath $packageSources
    Assert-PackageOrtProviderSet -Path $MsixPath -Expected $names -Label 'MSIX'
}
# The source wheel might have changed while packages were being checked.
$null = Assert-ChainOrtGpuRuntime @runtimeProof
Assert-LockedDemoModel
Write-Host "Windows x64 $Variant GPU package bytes verified; GPU execution remains unverified."
