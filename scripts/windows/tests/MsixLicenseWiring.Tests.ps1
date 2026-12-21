#requires -Version 7.0
BeforeAll {
    # This checks the MSIX license call sites in the hooks and the driver's MSIX plan, not a completed Windows package.
    Import-Module (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\tests\TestHarness.psm1') `
      -Function ConvertTo-TestScriptAst, Get-TestAstCommands, Get-TestCommandArguments, Assert-Throws -ErrorAction Stop
    Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
    function Get-MsixScriptModel([string]$Source) {
      $ast = ConvertTo-TestScriptAst -Text $Source
      return [pscustomobject]@{
        Copies = @(Get-TestAstCommands -Ast $ast -Name 'Copy-PackageLicense')
        Checks = @(Get-TestAstCommands -Ast $ast -Name 'Invoke-BuildExternal' | Where-Object { $_.Extent.Text.Contains('$licenseVerifier') })
        OrtCopies = @(Get-TestAstCommands -Ast $ast -Name 'Copy-ChainOrtWheelLicenses')
        OrtStore = @(Get-TestAstCommands -Ast $ast -Name 'Copy-OrtWheelLicenses')
        OrtChecks = @(Get-TestAstCommands -Ast $ast -Name 'Assert-OrtWheelLicensesInPackage')
      }
    }
    function Assert-MsixLicenseWiring([string]$Source) {
      $model = Get-MsixScriptModel $Source
      Assert-SingleCommandArguments -Commands $model.Copies -Expected @{ Path = '$licenseSource'; Destination = '$payloadDir' } `
        -CountFailure 'Expected one MSIX project license staging call' -ValueFailure 'Wrong MSIX license source or destination'
      $checks = $model.Checks
      if ($checks.Count -ne 1 -or -not $checks[0].Extent.Text.Contains('$msixFile')) { throw 'Expected the completed MSIX license check' }
      $ortCopies = $model.OrtCopies
      $ortStore = $model.OrtStore
      $ortChecks = $model.OrtChecks
      if ($ortStore.Count -ne 1 -or -not $ortStore[0].Extent.Text.Contains('-WheelDir (Get-OrtChainWheelStore)')) { throw 'Expected ONNX license staging from the chain wheel' }
      if ($ortCopies.Count -ne 2 -or $ortChecks.Count -ne 3 -or @($ortChecks | Where-Object { $_.Extent.Text.Contains('$msixFile') }).Count -ne 1) { throw 'Expected ONNX license staging and checks for the install tree, ZIP and MSIX' }
    }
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
  BeforeAll {
      $script:source = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\modules\Accelerant.BuildHooks.psm1') -Raw
  }

  It 'stages and checks the project license' { Assert-MsixLicenseWiring $script:source }

  It 'rejects removing either the staging call or the artifact check' {
    $model = Get-MsixScriptModel $script:source
    $copy = $model.Copies[0]
    $check = $model.Checks[0]
    $ortCopies = $model.OrtCopies
    $ortChecks = $model.OrtChecks
    foreach ($call in @($copy, $check) + $ortCopies + $model.OrtStore + $ortChecks) {
      $mutant = $script:source.Replace($call.Extent.Text, "Write-Output 'removed'")
      $mutant | Should -Not -Be $script:source
      Assert-Throws -Body { Assert-MsixLicenseWiring $mutant } -MessagePattern 'license'
    }
    $store = $model.OrtStore[0].Extent.Text
    $otherStore = $script:source.Replace($store, $store.Replace('(Get-OrtChainWheelStore)', "'C:\wheels'"))
    $otherStore | Should -Not -Be $script:source
    Assert-Throws -Body { Assert-MsixLicenseWiring $otherStore } -MessagePattern 'chain wheel'
  }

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
