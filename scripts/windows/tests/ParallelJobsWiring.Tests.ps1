#requires -Version 7.0

# This reads the wrapper and the hub driver's wiring; it runs no CMake build.
Describe 'Windows build parallelism' {
    BeforeAll {
        Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
        $script:hub = Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts'
    }

    It 'keeps the default unlimited and hands an explicit limit to the driver, which forwards it to every CMake build' {
        $wrapper = Get-BuildScriptAst -Path (Join-Path $PSScriptRoot '..\Build-Windows.ps1')
        (Get-BuildScriptParameter -Ast $wrapper -Name 'ParallelJobs').DefaultValue.Extent.Text | Should -Be '0'
        $wrapper.Extent.Text | Should -Match 'foreach \(\$name in @\(\$PSBoundParameters\.Keys'
        $driver = Get-BuildScriptAst -Path (Join-Path $script:hub 'build\Invoke-CmakeProductBuild.ps1')
        $null = Get-BuildScriptParameter -Ast $driver -Name 'ParallelJobs'
        $module = Get-BuildScriptAst -Path (Join-Path $script:hub 'modules\WindowsCMakeProduct.Common.psm1')
        $calls = @(Get-TestAstCommands -Ast $module -Name 'Invoke-CmakeConfigureAndBuild')
        $rowBuild = Get-BuildFunctionSource -Ast $module -Name 'Invoke-CmakeProductRowBuild'
        if ($calls.Count -ne 1 -or -not $rowBuild.Contains("ParallelJobs = [int]`$Product.Options['ParallelJobs']")) {
            throw 'Each Windows CMake build must go through the driver row build, which forwards ParallelJobs.'
        }
    }
}
