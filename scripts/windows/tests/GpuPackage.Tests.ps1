#requires -Version 7.0
# The check of a candidate's ZIP for its two receipts; stand-ins take the place of the clean start, Python and the demo.

Describe 'Windows GPU package check' {
    BeforeAll {
        . (Join-Path $PSScriptRoot '../Resolve-BuildModule.ps1')
        Import-BuildModule @('WindowsScripts.Shared')
        $scripts = Join-Path $TestDrive 'repo/scripts/windows'
        $null = New-Item -ItemType Directory -Path $scripts -Force
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../Test-GpuPackage.ps1') -Destination $scripts
        # The hub's modules are the checkout's own.
        ". '$(Join-Path $PSScriptRoot '../Resolve-BuildModule.ps1')'" | Set-Content -LiteralPath (Join-Path $scripts 'Resolve-BuildModule.ps1')
        $script:check = Join-Path $scripts 'Test-GpuPackage.ps1'
        $script:calls = Join-Path $TestDrive 'calls.txt'
        # Like the real one it starts the program; a run with --profile leaves its profile.
        @'
param([string]$Executable, [string[]]$Arguments = @('--gst_check'), [switch]$PreserveGpuRuntimePath, [switch]$PoisonPluginPath)
$switches = @('PreserveGpuRuntimePath', 'PoisonPluginPath').Where({ $PSBoundParameters.ContainsKey($_) })
(@(Split-Path -Leaf $Executable) + $switches + $Arguments) -join ' ' | Add-Content -LiteralPath $env:CHECK_CALLS
$prefix = $Arguments.IndexOf('--profile')
if ($prefix -ge 0) { '[]' | Set-Content -LiteralPath ($Arguments[$prefix + 1] + '_1.json') }
'@ | Set-Content -LiteralPath (Join-Path $scripts 'Test-WindowsGpuCleanHost.ps1')
        function global:python {
            (@(Split-Path -Leaf $args[1]) + $args[2..($args.Count - 1)]) -join ' ' | Add-Content -LiteralPath $env:CHECK_CALLS
            $global:LASTEXITCODE = [int]((Split-Path -Leaf $args[1]) -eq $env:CHECK_FAILS)
        }

        function New-Candidate([string]$Name, [string[]]$Program = @('AccelerANTgine.exe', 'AccelerANTgine_demo.exe'), [int]$Archives = 1) {
            $tree = Join-Path $TestDrive "$Name-tree"
            $null = New-Item -ItemType Directory -Path (Join-Path $tree 'AccelerANTgine-1.2.3/bin'), (Join-Path $TestDrive "$Name/packages") -Force
            foreach ($file in $Program) { 'program' | Set-Content -LiteralPath (Join-Path $tree "AccelerANTgine-1.2.3/bin/$file") }
            foreach ($number in 1..$Archives) {
                [System.IO.Compression.ZipFile]::CreateFromDirectory($tree, (Join-Path $TestDrive "$Name/packages/engine-$number.zip"))
            }
            return Join-Path $TestDrive "$Name/packages"
        }

        # Runs the check as the hub does and returns what it refused with, or nothing; a provider stands for the machine with the GPU.
        function Invoke-Check([string]$Packages, [string]$Provider, [string]$Index, [string]$FailingTool = 'none') {
            Set-Content -LiteralPath $script:calls -Value @()
            $evidence = $null
            if ($Provider) { $evidence = (New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $Packages) 'evidence')).FullName }
            $variables = @{
                GPU_PACKAGE_DIR = $Packages; GPU_EVIDENCE_DIR = $evidence; GPU_VENDOR = 'amd'; GPU_PROVIDER = $Provider; GPU_DEVICE_INDEX = $Index
                CHECK_CALLS = $script:calls; CHECK_FAILS = $FailingTool
            }
            Invoke-WithProcessEnvironment -Environment $variables -ScriptBlock { try { & $script:check; '' } catch { $_.Exception.Message } }
        }

        function Get-Called { @(Get-Content -LiteralPath $script:calls).ForEach({ $_.Replace($TestDrive.ToString(), '').Replace('\', '/') }) }
        $script:model = '/repo/models/deim_dfine_n_coco.onnx'
        $script:fetch = 'fetch-data-lock.py --lock /repo/models/models.lock'
    }
    AfterAll { Remove-Item -LiteralPath Function:python -ErrorAction SilentlyContinue }

    It 'starts the packaged programs on the CPU on a clean host' {
        Invoke-Check (New-Candidate 'clean') | Should -BeExactly ''
        Get-Called | Should -Be @(
            $script:fetch
            'AccelerANTgine.exe --gst_check'
            'AccelerANTgine_demo.exe PoisonPluginPath --video-check --device cpu'
            "AccelerANTgine_demo.exe --onnx-only --model $script:model --device cpu"
        )
    }

    It 'profiles and compares <provider> on the GPU <index> and leaves the evidence' -ForEach @(
        @{ provider = 'cuda'; index = '0' }, @{ provider = 'directml'; index = '2' }
    ) {
        Invoke-Check (New-Candidate $provider) $provider $index | Should -BeExactly ''
        $evidence = "/$provider/evidence"
        Get-Called | Should -Be @(
            $script:fetch
            if ($provider -eq 'directml') { "verify-dxgi-adapter.py --vendor amd --index $index" }
            "AccelerANTgine_demo.exe PreserveGpuRuntimePath --onnx-only --device-id $index --profile $evidence/onnx-profile"
            "verify_ort_profile.py $evidence/onnx-profile_1.json --device $provider"
            "AccelerANTgine_demo.exe PreserveGpuRuntimePath --video-check --model $script:model --device $provider --device-id $index --profile $evidence/video-profile"
            "verify_ort_profile.py $evidence/video-profile_1.json --device $provider"
            "check_gpu_detector_parity.py /$provider/unpacked/AccelerANTgine-1.2.3/bin --device $provider --directml-index $index"
        )
    }

    It 'stops when <tool> fails' -ForEach @(
        @{ tool = 'fetch-data-lock.py'; refusal = 'Cannot fetch the locked model.' }
        @{ tool = 'verify-dxgi-adapter.py'; refusal = 'DXGI adapter 0 is not a physical amd GPU.' }
        @{ tool = 'verify_ort_profile.py'; refusal = 'No model operator of onnx-profile ran on directml.' }
        @{ tool = 'check_gpu_detector_parity.py'; refusal = 'The packaged demo does not detect the same on the GPU as on the CPU.' }
    ) {
        Invoke-Check (New-Candidate "broken-$tool") 'directml' '0' $tool | Should -BeExactly $refusal
        @(Get-Called)[-1] | Should -BeLike "$tool*"
    }

    It 'refuses a candidate with two ZIPs or without the demo' {
        Invoke-Check (New-Candidate 'two' -Archives 2) | Should -BeLike 'Expected one *.zip in *, found 2.'
        Invoke-Check (New-Candidate 'none' -Program 'AccelerANTgine.exe') | Should -BeLike 'Expected one AccelerANTgine_demo.exe in *, found 0.'
    }
}
