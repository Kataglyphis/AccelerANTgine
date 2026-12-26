#requires -Version 7.0
# Test-WindowsGpuImage.ps1's own choices over a synthetic image; the hub's Ort.GpuRuntime.Tests.ps1 grades the proof itself.

BeforeAll {
    Import-Module (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\tests\WindowsOrtGpu.Fixture.psm1') -ErrorAction Stop
    function New-PreflightImage([string[]]$Without = @()) {
        New-GpuRuntimeCase -Dir (Join-Path $TestDrive ([guid]::NewGuid().ToString('N'))) -Without $Without
    }
    function Invoke-GpuPreflight([object]$Image, [string]$Variant, [string]$TargetArch = 'amd64') {
        & (Join-Path $PSScriptRoot '..\Test-WindowsGpuImage.ps1') -Variant $Variant -OnnxRoot $Image.Chain -WheelDir $Image.Wheels -TargetArch $TargetArch
    }
}

Describe 'Windows GPU image preflight' {
    It 'accepts an image whose DLLs are those of its wheel, for both vendors' {
        $image = New-PreflightImage
        foreach ($variant in 'nvidia', 'amd') { { Invoke-GpuPreflight $image $variant } | Should -Not -Throw }
    }

    It 'holds an NVIDIA image to its CUDA provider, which an AMD package does not ship' {
        $image = New-PreflightImage
        Set-GpuRuntimeDll -Case $image -Name 'onnxruntime_providers_cuda.dll' -Tag 'other build'
        { Invoke-GpuPreflight $image nvidia } | Should -Throw '*differs from the matching wheel*'
        { Invoke-GpuPreflight $image amd } | Should -Not -Throw
    }

    It 'asks for DirectML in an AMD image only' {
        $image = New-PreflightImage -Without 'DirectML.dll'
        { Invoke-GpuPreflight $image amd } | Should -Throw '*DirectML.dll is missing*'
        { Invoke-GpuPreflight $image nvidia } | Should -Not -Throw
    }

    It 'refuses an ARM64 target' {
        { Invoke-GpuPreflight (New-PreflightImage) nvidia arm64 } | Should -Throw '*ARM GPU packages*'
    }
}
