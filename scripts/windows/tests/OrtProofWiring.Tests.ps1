#requires -Version 7.0

# This checks G6 wiring in the hooks and the hub driver's order, and parse failures, not a running Windows build.

Describe 'ONNX Runtime proof wiring' {
    BeforeAll {
        Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
        # The one Invoke-BuildStep whose -StepName starts with $StepName, as an AST; a step that is gone or doubled throws.
        function Get-BuildStep([string]$StepName, [hashtable]$Source = @{}) {
            return Get-UniqueBuildAstNode -Ast (Get-BuildScriptAst @Source) -StepName $StepName
        }
        $script:settings = Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot '..\Build-Windows.config.psd1')
        $script:driver = Get-BuildScriptAst -Path (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\modules\WindowsCMakeProduct.Common.psm1')
    }

    It 'rejects a malformed build script before accepting its step (mutation)' {
        $broken = Join-Path $TestDrive 'Build-Windows.ps1'
        Set-Content -LiteralPath $broken -Value @('Invoke-BuildStep -StepName "ClangCL Release Build" -Script {}', 'if (')
        $message = ''
        try { $null = Get-BuildStep -StepName 'ClangCL Release Build' -Source @{ Path = $broken } } catch { $message = $_.Exception.Message }
        $message | Should -Match 'parse errors'
    }

    It 'proves the install tree CPack packs, after --install and before the driver packages (mutation)' {
        $text = Get-BuildFunctionSource -Ast (Get-BuildScriptAst) -Name 'Complete-AccelerantReleaseBuild'
        Assert-TextOrder -Text $text -Marker '"--install", $release', 'Assert-ChainOrtTree -Root $installProof -OrtDirectory'
        $script:settings.Hooks.PostBuild['clangcl-release'] | Should -Be 'Complete-AccelerantReleaseBuild'
        $rowBuild = Get-BuildFunctionSource -Ast $script:driver -Name 'Invoke-CmakeProductRowBuild'
        Assert-TextOrder -Text $rowBuild -Marker "-Point 'PostBuild'", 'Invoke-CmakeProductPackage -Product'
    }

    It 'proves the portable bundle after New-PortableBundle made it, which refuses an incomplete install tree (mutation)' {
        $text = Get-BuildFunctionSource -Ast (Get-BuildScriptAst) -Name 'Assert-AccelerantBundle'
        $text | Should -Match ([regex]::Escape('Assert-ChainOrtTree -Root $portable.Bundle'))
        $script:settings.Hooks.PostBundle | Should -Be 'Assert-AccelerantBundle'
        $script:settings.Bundle.RequireCompleteInstall | Should -Be $true
        $bundle = Get-BuildFunctionSource -Ast $script:driver -Name 'Invoke-CmakeProductBundle'
        Assert-TextOrder -Text $bundle -Marker 'New-PortableBundle ', "-RequireCompleteInstall:([bool]`$bundle['RequireCompleteInstall'])", "-Point 'PostBundle'"
    }

    It 'takes the proof from the hub, which this repo no longer carries a copy of' {
        . (Join-Path $PSScriptRoot '..\Resolve-BuildModule.ps1')
        (Resolve-BuildModule -Name 'WindowsOrtPayload.Common') | Should -Match 'third_party[\\/]ANTfrastructure[\\/]'
        Test-Path (Join-Path $PSScriptRoot '..\modules\WindowsOrtBundle.Common.psm1') | Should -Be $false
    }
}
