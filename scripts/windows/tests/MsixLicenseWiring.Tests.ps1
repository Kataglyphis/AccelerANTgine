#requires -Version 7.0
BeforeAll {
    # This checks the CMake install of the ONNX texts and the driver's MSIX plan; PackageTexts.Tests.ps1 runs the license checks.
    Import-Module (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\tests\TestHarness.psm1') `
      -Function ConvertTo-TestScriptAst, Assert-Throws -ErrorAction Stop
    Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
    function Assert-OrtInstallLicenseWiring([string]$Source) {
      foreach ($name in 'LICENSE', 'ThirdPartyNotices.txt') {
        if (-not $Source.Contains(('${KATAGLYPHIS_PACKAGE_DLL_DIR}/licenses/onnxruntime/' + $name))) { throw "Missing ONNX install text: $name" }
      }
    }
    # The hub driver plans MSIX as a critical step unless -SkipMsix; this reads that plan for this repo's settings.
    function Get-MsixPlanStep([bool]$Skip) {
      $hub = Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\modules'
      foreach ($name in 'WindowsScripts.Shared', 'WindowsBuild.Common', 'WindowsConfig.Common', 'WindowsTargetArch.Common', 'WindowsCrossBundle.Common', 'WindowsCMakeProduct.Common') {
        Import-Module (Join-Path $hub "$name.psm1") -DisableNameChecking -ErrorAction Stop
      }
      $repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
      $settings = Read-CmakeProductSettings -RepoRoot $repo
      $options = @{ WorkspaceDir = $repo; FastBuildDir = (Join-Path $TestDrive 'fast'); TargetArch = 'amd64'; Configurations = @('clangcl-release'); SkipMsix = $Skip }
      $product = New-CmakeProductState -Settings $settings -RepoRoot $repo -Options $options
      return @(Get-CmakeProductStepPlan -Product $product | Where-Object { $_.Name -eq 'MSIX packaging' })
    }
}

Describe 'MSIX project license wiring' {
  It 'installs both ONNX texts from the matched package build' {
    $cmake = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\..\..\cmake\SystemLibDependencies.cmake') -Raw
    Assert-OrtInstallLicenseWiring $cmake
    foreach ($name in 'LICENSE', 'ThirdPartyNotices.txt') {
      $path = '${KATAGLYPHIS_PACKAGE_DLL_DIR}/licenses/onnxruntime/' + $name
      $mutant = $cmake.Replace($path, 'removed')
      Assert-Throws -Body { Assert-OrtInstallLicenseWiring $mutant } -MessagePattern 'Missing ONNX install text'
    }
  }

  It 'keeps selected MSIX as a critical step and leaves explicit skipping available' {
    $selected = @(Get-MsixPlanStep -Skip $false)
    $selected.Count | Should -Be 1
    $selected[0].Critical | Should -Be $true
    @(Get-MsixPlanStep -Skip $true).Count | Should -Be 0
  }

  It 'stages the payload through the MsixStage hook and checks the package through MsixVerify' {
    $settings = Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot '..\Build-Windows.config.psd1')
    $settings.Hooks.MsixStage | Should -Be 'New-AccelerantMsixStage'
    $settings.Hooks.MsixVerify | Should -Be 'Assert-AccelerantMsix'
  }

  It 'rejects missing and duplicate AST selections, including a weakened selector mutant' {
    $empty = ConvertTo-TestScriptAst -Text 'Write-Output "no step"'
    $duplicate = ConvertTo-TestScriptAst -Text 'Invoke-BuildStep -StepName "MSIX Packaging"; Invoke-BuildStep -StepName "MSIX Packaging"'
    Assert-Throws -Body { Get-UniqueBuildAstNode -Ast $empty -StepName 'MSIX Packaging' } -MessagePattern 'found 0'
    Assert-Throws -Body { Get-UniqueBuildAstNode -Ast $duplicate -StepName 'MSIX Packaging' } -MessagePattern 'found 2'
    $fixtureText = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -Raw
    $fixtureAst = ConvertTo-TestScriptAst -Text $fixtureText
    $definition = Get-BuildFunctionSource -Ast $fixtureAst -Name 'Get-UniqueBuildAstNode'
    $mutant = $definition.Replace('if ($nodes.Count -ne 1)', 'if ($nodes.Count -eq 0)')
    $mutant | Should -Not -Be $definition
    & {
      param($mutantText, $duplicateAst)
      . ([scriptblock]::Create($mutantText))
      Assert-Throws -Body {
        Assert-Throws -Body { Get-UniqueBuildAstNode -Ast $duplicateAst -StepName 'MSIX Packaging' } -MessagePattern 'found 2'
      } -MessagePattern 'expected an exception'
    } $mutant $duplicate
  }
}
