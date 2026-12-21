#requires -Version 7.0
# This runs the hook module's GPU package helper against stubs; it builds nothing and runs no GPU check.

Describe 'Windows build step helpers' {
    BeforeAll {
        Import-Module (Join-Path $PSScriptRoot 'BuildAstFixture.psm1') -ErrorAction Stop
        . (Get-BuildFunctionBlock 'Assert-GpuCandidatePackage')
    }

    It 'checks only a GPU candidate and forwards an MSIX only when the step names one (mutation)' {
        $checks = [Collections.Generic.List[string]]::new()
        function Invoke-GpuCandidateCheck { param($Name, $Arguments) $checks.Add("$Name $(@($Arguments.Keys | Sort-Object) -join ',')") }
        Set-Variable -Name OrtVariant -Value 'cpu'
        Assert-GpuCandidatePackage -Bundle 'bundle' -PackageDir 'packages' -MsixPath 'app.msix'
        Set-Variable -Name OrtVariant -Value 'nvidia'
        Assert-GpuCandidatePackage -Bundle 'bundle' -PackageDir 'packages'
        Assert-GpuCandidatePackage -Bundle 'bundle' -PackageDir 'packages' -MsixPath 'app.msix'
        ($checks -join ';') | Should -Be 'Test-WindowsGpuPackages.ps1 Bundle,PackageDir;Test-WindowsGpuPackages.ps1 Bundle,MsixPath,PackageDir'
    }
}
