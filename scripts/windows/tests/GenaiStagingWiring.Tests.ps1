#requires -Version 7.0

# This checks the StageTests hook's wiring, not a Windows build or a loaded DLL; the hub tests the copy itself.
Describe 'ONNX Runtime GenAI staging for the staged suites' {
    BeforeAll {
        Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
        $script:ast = Get-BuildScriptAst
    }

    It 'stages GenAI, its own imports and the test model beside the suites in the StageTests hook (mutation)' {
        $settings = Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot '..\Build-Windows.config.psd1')
        $settings.Hooks.StageTests | Should -Be 'Add-AccelerantStagedRuntime'
        $text = Get-BuildFunctionSource -Ast $script:ast -Name 'Add-AccelerantStagedRuntime'
        foreach ($pattern in 'Copy-ChainGenAiBeside -Destination \$tests', 'Copy-PeImportClosure -Path @\(\$genai\)', "Join-Path \`$release 'test-models'") {
            $text | Should -Match $pattern
        }
    }
}
