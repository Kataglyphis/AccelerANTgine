#requires -Version 7.0

BeforeAll {
    # Synthetic PE files and wheels test image inputs; they do not establish GPU execution.
    Import-Module (Join-Path $PSScriptRoot '..\..\..\third_party\ANTfrastructure\windows\scripts\tests\TestHarness.psm1') -Function New-TestPeFile -ErrorAction Stop
    $script:runtimeNames = @('onnxruntime.dll', 'onnxruntime_providers_shared.dll', 'onnxruntime_providers_cuda.dll', 'DirectML.dll', 'onnxruntime_providers_dnnl.dll')
    function Invoke-GpuPreflight([hashtable]$Fixture, [string]$Variant, [hashtable]$Extra = @{}) {
        & $script:scriptPath -Variant $Variant -OnnxRoot $Fixture.Ort -WheelDir $Fixture.Wheels @Extra
    }
    function Write-FixtureAlteredInput([hashtable]$Fixture, [string]$Name, [string]$Tag = 'different bytes') {
        New-TestPeFile -Path (Join-Path $Fixture.Bin $Name) -Tag $Tag
    }
    function Assert-FixtureRejected {
        param([hashtable]$Fixture, [string]$Variant, [string]$Pattern, [string]$TargetArch = 'amd64')
        $message = ''
        try { Invoke-GpuPreflight $Fixture $Variant @{ TargetArch = $TargetArch } } catch { $message = $_.Exception.Message }
        if ($message -notmatch $Pattern) { throw "Expected '$Pattern', got '$message'" }
    }
    function New-GpuImageFixture {
        $root = Join-Path $TestDrive ([guid]::NewGuid().ToString('N'))
        $bin = Join-Path $root 'ort\bin'
        $lib = Join-Path $root 'ort\lib'
        $wheels = Join-Path $root 'wheels'
        $null = New-Item -ItemType Directory -Path $bin, $lib, $wheels -Force
        foreach ($name in $script:runtimeNames) {
            New-TestPeFile -Path (Join-Path $bin $name) -Tag $name
        }
        $wheel = Join-Path $wheels 'onnxruntime_gpu-1.0.0-cp315-cp315-win_amd64.whl'
        $zip = [IO.Compression.ZipFile]::Open($wheel, [IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($name in $script:runtimeNames) {
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $bin $name), "onnxruntime/capi/$name") | Out-Null
            }
            foreach ($name in 'LICENSE', 'ThirdPartyNotices.txt') {
                $entry = $zip.CreateEntry("onnxruntime/$name")
                $writer = [IO.StreamWriter]::new($entry.Open())
                try { $writer.Write('fixture text') } finally { $writer.Dispose() }
            }
        } finally { $zip.Dispose() }
        return @{ Ort = (Join-Path $root 'ort'); Bin = $bin; Lib = $lib; Wheels = $wheels }
    }
}

Describe 'Windows GPU image preflight' {
    BeforeAll {
        $script:scriptPath = Join-Path $PSScriptRoot '..\Test-WindowsGpuImage.ps1'
    }

    It 'rejects ARM targets' {
        $f = New-GpuImageFixture
        Assert-FixtureRejected $f nvidia -TargetArch arm64 'ARM GPU packages'
    }

    It 'accepts matching x64 AMD inputs and rejects a bad shared bridge or ARM DirectML' {
        $f = New-GpuImageFixture
        Invoke-GpuPreflight $f amd
        Write-FixtureAlteredInput $f 'onnxruntime_providers_shared.dll' 'different bytes'
        Assert-FixtureRejected $f amd 'differs from the matching wheel'
        Write-FixtureAlteredInput $f 'onnxruntime_providers_shared.dll' 'onnxruntime_providers_shared.dll'
        Write-FixtureAlteredInput $f 'DirectML.dll' 'different bytes'
        Assert-FixtureRejected $f amd 'differs from the matching wheel'
        New-TestPeFile -Path (Join-Path $f.Bin 'DirectML.dll') -Machine 0xAA64
        Assert-FixtureRejected $f amd 'PE machine'
    }

    It 'accepts matching x64 NVIDIA inputs and rejects missing, mismatched or ARM providers' {
        $f = New-GpuImageFixture
        Invoke-GpuPreflight $f nvidia
        $provider = Join-Path $f.Bin 'onnxruntime_providers_cuda.dll'
        $libProvider = Join-Path $f.Lib 'onnxruntime_providers_cuda.dll'
        Move-Item -LiteralPath $provider -Destination $libProvider
        Invoke-GpuPreflight $f nvidia
        Move-Item -LiteralPath $libProvider -Destination $provider
        Remove-Item -LiteralPath $provider
        Assert-FixtureRejected $f nvidia 'onnxruntime_providers_cuda'
        New-TestPeFile -Path $provider -Machine 0xAA64
        Assert-FixtureRejected $f nvidia 'PE machine'
        New-TestPeFile -Path $provider -Tag 'different bytes'
        Assert-FixtureRejected $f nvidia 'differs from the matching wheel'
    }

    It 'rejects a missing DirectML redistributable and a wheel mismatch' {
        $f = New-GpuImageFixture
        Remove-Item -LiteralPath (Join-Path $f.Bin 'DirectML.dll')
        Assert-FixtureRejected $f amd 'DirectML'
        New-TestPeFile -Path (Join-Path $f.Bin 'DirectML.dll')
        Write-FixtureAlteredInput $f 'onnxruntime.dll' 'different core'
        Assert-FixtureRejected $f amd 'matched 0 wheels'
    }

    It 'holds the DNNL provider to the wheel when the image has it' {
        $f = New-GpuImageFixture
        Write-FixtureAlteredInput $f 'onnxruntime_providers_dnnl.dll'
        foreach ($variant in 'nvidia', 'amd') { Assert-FixtureRejected $f $variant 'differs from the matching wheel' }
        Remove-Item -LiteralPath (Join-Path $f.Bin 'onnxruntime_providers_dnnl.dll')
        foreach ($variant in 'nvidia', 'amd') { Invoke-GpuPreflight $f $variant }
    }
}
