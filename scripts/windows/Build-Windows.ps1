#requires -Version 7.0
# The hub's Invoke-CmakeProductBuild.ps1 runs the steps from Build-Windows.config.psd1; see third_party/ANTfrastructure/docs/cmake-product-build.md.
[CmdletBinding()]
param(
    [string]$WorkspaceDir = $PWD.Path,
    [string[]]$BuildTargets = @("clangcl-debug", "clangcl-profile", "clangcl-release"),
    # Another settings file; Build-Windows.config.psd1 beside this script by default, which also defaults FastBuildDir and LogDir.
    [string]$ConfigPath,
    [string]$FastBuildDir,
    [string]$LLVMBinPath,
    [string]$LogDir,
    [switch]$SkipFormat,
    [switch]$SkipClangTidy,
    [switch]$SkipMSIX,
    # Past a failed critical step too, so one local run lists every failure; the exit code is still 1.
    [switch]$ContinueOnError,
    # Instruments clangcl-debug and reports its tests' line cover under logs\coverage (the Coverage section).
    [switch]$Coverage,
    # Builds clangcl-release instrumented, runs the perf suite and merges its profiles into pgo\ (the Pgo section); packages nothing.
    [switch]$PgoTrain,
    # The profile -PgoTrain writes and Release reads, instead of the Pgo section's pgo\AccelerANTgine.profdata.
    [string]$PgoProfile = '',
    [ValidateSet('cpu', 'nvidia', 'amd')][string]$OrtVariant = 'cpu',
    [ValidateRange(0, 1024)][int]$ParallelJobs = 0,
    # amd64 (alias x64) or arm64; empty means the image's WINDOWS_TARGET_ARCH, else amd64.
    [string]$TargetArch = '',
    # Release also builds the four suites and stages them in dist\windows-<arch>-tests (arm64 run job, x64 host run).
    [switch]$StageTests
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

# The shared bootstrap names the exact `git submodule update` fix when the submodule is missing.
. (Join-Path $PSScriptRoot 'Resolve-BuildModule.ps1')
# At the top level, so the driver's Get-Command finds the hooks.
Import-Module (Join-Path $PSScriptRoot 'modules' 'Accelerant.BuildHooks.psm1') -DisableNameChecking

$forward = @{ WorkspaceDir = $WorkspaceDir; Configurations = $BuildTargets; HookArguments = @{ OrtVariant = $OrtVariant } }
foreach ($name in @($PSBoundParameters.Keys | Where-Object { $_ -notin 'WorkspaceDir', 'BuildTargets', 'ConfigPath', 'OrtVariant' })) {
    $forward[$name] = $PSBoundParameters[$name]
}
if ($ConfigPath) { $forward['SettingsFile'] = $ConfigPath }
# A GPU candidate builds in its own tree, fast directory and dist folder, so it never clobbers the CPU build.
if ($OrtVariant -ne 'cpu') { $forward['Variant'] = "gpu-$OrtVariant" }
$driver = Join-Path (Get-BuildModuleSearchRoot)[0] '..' 'build' 'Invoke-CmakeProductBuild.ps1'
& $driver -RepoRoot (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)) @forward
exit $LASTEXITCODE
