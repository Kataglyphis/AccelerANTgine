#requires -Version 7.0
# The workflow wiring gate does not test Gallery availability or run the container build.

Describe 'Windows CI quality reuse' {
    BeforeAll {
        $workflows = Join-Path $PSScriptRoot '../../../.github/workflows'
        $script:quality = Get-Content -Raw -LiteralPath (Join-Path $workflows 'lint-gates.yml')
        $script:lane = Get-Content -Raw -LiteralPath (Join-Path $workflows 'windows-x64.yml')
    }

    It 'calls the reusable lint workflow' {
        ($script:quality -match 'uses: Kataglyphis/ANTfrastructure/\.github/workflows/lint-gates\.yml@develop') | Should -Be $true
    }

    It 'checks the PowerShell under scripts, strict on complexity and advisory on the analyzer' {
        ($script:quality -match '(?m)^\s+powershell-path: scripts\s*$') | Should -Be $true
        ($script:quality -match '(?m)^\s+powershell-analyzer-strict: false\s*$') | Should -Be $true
        ($script:quality -notmatch 'powershell-strict:') | Should -Be $true
    }

    It 'does not install Gallery modules directly in the lane' {
        ($script:lane -notmatch 'Install-Module\s+(PSScriptAnalyzer|Pester)') | Should -Be $true
        ($script:quality -notmatch 'Install-Module\s+(PSScriptAnalyzer|Pester)') | Should -Be $true
    }
}
