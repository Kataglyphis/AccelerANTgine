#requires -Version 7.0
# The hooks Build-Windows.config.psd1 names for the hub's Invoke-CmakeProductBuild.ps1; hub calls resolve from Hooks.HubModules.

Set-StrictMode -Version Latest

# Initialize-AccelerantBuild sets these from the run before any step, so every helper reads the same variant and target.
$script:OrtVariant = 'cpu'
$script:TargetArch = 'amd64'
$script:packageArch = 'x64'
# The MSIX payload's license sources, which Assert-AccelerantMsix reads back from the finished package.
$script:MsixLicenses = $null

# Failure is the whole refusal, so each caller keeps its own message.
function Assert-BuildPath {
    param(
        [Parameter(Mandatory)][string]$Path,
        [Parameter(Mandatory)][ValidateSet('Leaf', 'Container')][string]$PathType,
        [Parameter(Mandatory)][string]$Failure
    )
    if (-not (Test-Path -LiteralPath $Path -PathType $PathType)) { throw $Failure }
}

# Every GPU candidate check reads the variant, the chain ORT and its wheel store.
function Invoke-GpuCandidateCheck {
    param([Parameter(Mandatory)][string]$Name, [Parameter(Mandatory)][System.Collections.IDictionary]$Arguments)
    & (Join-Path (Split-Path -Parent $PSScriptRoot) $Name) -Variant $OrtVariant -OnnxRoot $env:ONNX_ROOT -WheelDir (Get-OrtChainWheelStore) @Arguments
}

# A CPU build ships no GPU closure, so only a GPU candidate's finished packages are checked.
function Assert-GpuCandidatePackage {
    param([Parameter(Mandatory)][string]$Bundle, [Parameter(Mandatory)][string]$PackageDir, [string]$MsixPath)
    if ($OrtVariant -ne 'cpu') { Invoke-GpuCandidateCheck -Name 'Test-WindowsGpuPackages.ps1' -Arguments $PSBoundParameters }
}

function Assert-GpuBuildRequest {
    param([string[]]$Requested = @(), [switch]$StageTests)
    if ($OrtVariant -eq 'cpu') { return }
    if ($TargetArch -ne 'amd64') { throw 'Windows GPU packages require x64; Windows ARM GPU packages are excluded.' }
    if ($Requested.Count -ne 1 -or $Requested[0] -ne 'clangcl-release' -or $StageTests) {
        throw 'Windows GPU candidates require only -BuildTargets clangcl-release without -StageTests.'
    }
    & (Join-Path (Split-Path -Parent $PSScriptRoot) 'Test-WindowsGpuHub.ps1')
    Invoke-GpuCandidateCheck -Name 'Test-WindowsGpuImage.ps1' -Arguments @{ TargetArch = $TargetArch }
}

# For host runs only: a VS 2022 runner's redistributable is older than the toolset the binaries import from.
function Copy-AppLocalVcRuntime {
    param(
        [Parameter(Mandatory)][pscustomobject]$Context,
        [Parameter(Mandatory)][string[]]$Destination
    )
    $crt = @()
    if ($env:VCToolsRedistDir) {
        $crt = @(Get-ChildItem -Path (Join-Path $env:VCToolsRedistDir "$packageArch\Microsoft.VC*.CRT\*.dll") -File -ErrorAction SilentlyContinue)
    }
    if ($crt.Count -eq 0) {
        Write-BuildLogWarning -Context $Context -Message "No VC++ runtime under VCToolsRedistDir ('$env:VCToolsRedistDir'); host runs of this tree use the host's redistributable."
        return
    }
    foreach ($dir in $Destination) {
        foreach ($dll in $crt) { Copy-Item -LiteralPath $dll.FullName -Destination $dir -Force }
    }
    Write-BuildLog -Context $Context -Message "App-local VC++ runtime: $($crt.Count) DLL(s) from $($crt[0].DirectoryName) -> $($Destination -join ', ')"
}

function Get-ImageGStreamerBin {
    if ($env:GSTREAMER_BIN) { return $env:GSTREAMER_BIN }
    return 'C:\runtime\bin'
}

# The shared bundler permits ORT-only builds, so this consumer keeps its missing-GStreamer hint.
function Write-MissingGStreamerBinWarning {
    param([Parameter(Mandatory)][pscustomobject]$Context)
    $gstBin = Get-ImageGStreamerBin
    if (-not (Test-Path -LiteralPath $gstBin -PathType Container)) {
        Write-BuildLogWarning -Context $Context -Message "GStreamer bin not found ($gstBin); host runs of this tree lack GStreamer."
    }
}

# GStreamer looks for plugins in <dir of gstreamer-1.0-0.dll, minus a trailing bin>\lib\gstreamer-1.0; build\bin holds that DLL.
function Get-ImageGStreamerPluginDir {
    return Join-Path (Split-Path -Parent (Get-ImageGStreamerBin)) 'lib\gstreamer-1.0'
}

function Get-ImageGStreamerPluginFile([string]$PluginDir, [string[]]$Name) {
    foreach ($plugin in $Name) {
        $file = Join-Path $PluginDir "$plugin.dll"
        if (Test-Path -LiteralPath $file -PathType Leaf) { $file }
    }
}

function Copy-ImageGStreamerTestPlugins {
    param(
        [Parameter(Mandatory)][pscustomobject]$Context,
        [Parameter(Mandatory)][string]$BuildRoot
    )
    $pluginDir = Get-ImageGStreamerPluginDir
    $destination = Join-Path $BuildRoot 'lib\gstreamer-1.0'
    New-Item -ItemType Directory -Force -Path $destination | Out-Null
    # The elements the GStreamer tests and benchmarks build pipelines from, decodebin and webrtcbin among them.
    $wanted = @('gstcoreelements', 'gstapp', 'gstvideotestsrc', 'gstvideoconvertscale', 'gstplayback', 'gstwebrtc')
    $copied = @(Get-ImageGStreamerPluginFile -PluginDir $pluginDir -Name $wanted | ForEach-Object {
            Copy-Item -LiteralPath $_ -Destination $destination -Force
            [IO.Path]::GetFileNameWithoutExtension($_)
        })
    $missing = @($wanted | Where-Object { $_ -notin $copied })
    if ($missing.Count) {
        Write-BuildLogWarning -Context $Context -Message "GStreamer test plugins missing from ${pluginDir}: $($missing -join ', '); the tests that need them skip, which allowed_skips refuses."
    }
    Write-BuildLog -Context $Context -Message "GStreamer test plugins: $($copied -join ', ') -> $destination"
}

function Copy-BuildMediaRuntime {
    param(
        [Parameter(Mandatory)][pscustomobject]$Context,
        [Parameter(Mandatory)][string]$BuildRoot,
        [switch]$StageTestPlugins,
        [switch]$CopyOrtBeside
    )
    $bin = Join-Path $BuildRoot 'bin'
    Write-MissingGStreamerBinWarning -Context $Context
    $null = Copy-MediaRuntimeBundle -Context $Context -TargetDir $bin -GStreamerRoot 'C:\runtime\bin'
    if ($StageTestPlugins) { Copy-ImageGStreamerTestPlugins -Context $Context -BuildRoot $BuildRoot }
    $null = Assert-ChainOrtTree -Root $bin
    Copy-AppLocalVcRuntime -Context $Context -Destination @($bin, $BuildRoot)
    # Suites at the build root must load the chain ORT before Windows ML's System32 copy.
    if ($CopyOrtBeside) { $null = Copy-ChainOrtBeside -OnnxRoot $env:ONNX_ROOT -Destination $BuildRoot }
}

# Plugins are loaded dynamically and must seed the same PE closure as the engine.
function Get-ImageGStreamerPackagePlugins {
    param([Parameter(Mandatory)][string]$Arch)
    $source = Get-ImageGStreamerPluginDir
    $required = @('coreelements', 'app', 'videotestsrc', 'videoconvertscale', 'playback', 'webrtc', 'nice', 'dtls', 'srtp', 'sctp', 'rtpmanager', 'rtp')
    $optional = @('videorate', 'rawparse', 'videoparsersbad', 'debugutilsbad', 'libav', 'jpeg', 'png', 'multifile', 'isomp4', 'rswebrtc', 'rsrtp', 'vpx', 'openh264', 'mediafoundation', 'winks', 'typefindfunctions')
    foreach ($name in $required) {
        if (-not (Get-ImageGStreamerPluginFile -PluginDir $source -Name "gst$name")) {
            throw "Required GStreamer plugin gst$name.dll is missing from $source"
        }
    }
    foreach ($file in (Get-ImageGStreamerPluginFile -PluginDir $source -Name @(($required + $optional) | ForEach-Object { "gst$_" }))) {
        $null = Assert-PeTargetMachine -Path $file -Arch $Arch -Context 'GStreamer package plugin'
        $file
    }
}

# Installed beside the DLLs, whose folder resolves its imports; webrtcsink needs a registry it wrote.
function Get-ImageGStreamerPackageScanner {
    param([Parameter(Mandatory)][string]$Arch)
    $root = Split-Path -Parent (Split-Path -Parent (Get-ImageGStreamerPluginDir))
    $file = Join-Path $root 'libexec\gstreamer-1.0\gst-plugin-scanner.exe'
    Assert-BuildPath -Path $file -PathType Leaf -Failure "gst-plugin-scanner.exe is missing from the image: $file"
    $null = Assert-PeTargetMachine -Path $file -Arch $Arch -Context 'GStreamer plugin scanner'
    $file
}

function Copy-ImageGStreamerPackagePlugins {
    param([Parameter(Mandatory)][string]$Destination, [Parameter(Mandatory)][string[]]$Plugins)
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    # A previous image may have contained optional plugins that the current image no longer supplies.
    foreach ($old in @(Get-ChildItem -LiteralPath $Destination -Force)) {
        if ($old.PSIsContainer -or $old.Name -notmatch '^gst[a-zA-Z0-9_-]+\.dll$') {
            throw "Unexpected file in GStreamer plugin staging directory: $($old.FullName)"
        }
        Remove-Item -LiteralPath $old.FullName -Force -ErrorAction Stop
    }
    foreach ($file in $Plugins) {
        Copy-Item -LiteralPath $file -Destination $Destination -Force
        Join-Path $Destination (Split-Path -Leaf $file)
    }
}

# ORT has one source, so every package's ORT license texts come from the chain's wheel.
function Copy-ChainOrtWheelLicenses {
    param([Parameter(Mandatory)][string]$OrtDll, [Parameter(Mandatory)][string]$Destination)
    Copy-OrtWheelLicenses -OrtDll $OrtDll -WheelDir (Get-OrtChainWheelStore) -Destination $Destination
}

# GenAI loads at run time, so no import closure finds it; a staged suite needs the chain DLL beside it.
function Copy-ChainGenaiBeside {
    param([Parameter(Mandatory)][string]$Destination)
    if (-not $env:ONNX_GENAI_ROOT) { throw 'ONNX_GENAI_ROOT is not set; the staged suites cannot load ONNX Runtime GenAI' }
    $dll = @('bin', 'lib') | ForEach-Object { Join-Path (Join-Path $env:ONNX_GENAI_ROOT $_) 'onnxruntime-genai.dll' } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (-not $dll) { throw "ONNX_GENAI_ROOT ($env:ONNX_GENAI_ROOT) holds no onnxruntime-genai.dll in bin\ or lib\" }
    Copy-Item -LiteralPath $dll -Destination $Destination -Force
    return (Join-Path $Destination 'onnxruntime-genai.dll')
}

# CPack names each installer relative to its package directory; a kind it did not produce is refused with Failure.
function Get-InstallerPackagePath {
    param(
        [Parameter(Mandatory)][string]$PackageDir,
        [string[]]$Installer = @(),
        [Parameter(Mandatory)][string]$Like,
        [Parameter(Mandatory)][string]$Failure
    )
    $names = @($Installer | Where-Object { $_ -like $Like })
    if ($names.Count -eq 0) { throw $Failure }
    foreach ($name in $names) { Join-Path $PackageDir $name }
}

# The install-time notices list every DLL the closure added; each ZIP and MSI must carry that exact list.
function Assert-InstallerNotice {
    param(
        [Parameter(Mandatory)][string]$Bundle,
        [Parameter(Mandatory)][string]$PackageDir,
        [string[]]$Installer = @()
    )
    $notices = Join-Path $Bundle 'licenses\THIRD-PARTY-NOTICES.txt'
    Assert-BuildPath -Path $notices -PathType Leaf -Failure "The install tree lacks $notices"
    $refusal = 'CPack produced no ZIP or no MSI for third-party notice verification'
    $zips = @(Get-InstallerPackagePath -PackageDir $PackageDir -Installer $Installer -Like '*.zip' -Failure $refusal)
    $msis = @(Get-InstallerPackagePath -PackageDir $PackageDir -Installer $Installer -Like '*.msi' -Failure $refusal)
    foreach ($zip in $zips) {
        Assert-PackageLicense -Path $zip -Pattern '*/licenses/THIRD-PARTY-NOTICES.txt' -LicensePath $notices
    }
    foreach ($msi in $msis) {
        Assert-MsiPackageLicense -Path $msi -FileName 'THIRD-PARTY-NOTICES.txt' -LicensePath $notices
    }
}

# Validate: before the log opens, so a refused GPU request exits non-zero without building anything.
function Initialize-AccelerantBuild {
    param([Parameter(Mandatory)][pscustomobject]$Product)
    $script:OrtVariant = if ($Product.Arguments['OrtVariant']) { [string]$Product.Arguments['OrtVariant'] } else { 'cpu' }
    $script:TargetArch = $Product.Arch
    $script:packageArch = $Product.PackageArch
    Assert-GpuBuildRequest -Requested $Product.Requested -StageTests:$Product.StageTests
}

# PreConfigure for the Release row: the demo model the package ships, then the arguments that name this run's paths and variant.
function Get-AccelerantReleaseConfigureArgs {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][pscustomobject]$Row)
    $modelFetcher = Join-Path $Product.Workspace 'third_party\ANTfrastructure\linux\scripts\lib\fetch-data-lock.py'
    $modelLock = Join-Path $Product.Workspace 'models\models.lock'
    $null = Invoke-BuildExternal -Context $Product.Context -File 'python' -Parameters @('-I', $modelFetcher, '--lock', $modelLock)
    # CPack installs package-dlls beside the executables.
    $packageDlls = Join-Path $Row.BuildPath 'package-dlls'
    $arguments = @("-DKATAGLYPHIS_PACKAGE_DLL_DIR=$($packageDlls -replace '\\', '/')", "-DKATAGLYPHIS_ORT_VARIANT=$OrtVariant")
    if ($OrtVariant -ne 'cpu') {
        # Before configure, so an image without the package plugins fails before the build.
        $null = Get-ImageGStreamerPackagePlugins -Arch $TargetArch
        $imageScanner = Get-ImageGStreamerPackageScanner -Arch $TargetArch
        $arguments += "-DKATAGLYPHIS_GST_PLUGIN_DIR=$((Join-Path $Row.BuildPath 'package-gst-plugins') -replace '\\', '/')"
        $arguments += "-DKATAGLYPHIS_GST_PLUGIN_SCANNER=$($imageScanner -replace '\\', '/')"
    }
    return @{ ConfigureArgs = $arguments }
}

# PostBuild for Debug and Profile: the image's GStreamer with the test plugins, the chain ORT and the VC++ runtime.
function Copy-AccelerantTestRuntime {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][pscustomobject]$Row)
    Copy-BuildMediaRuntime -Context $Product.Context -BuildRoot $Row.BuildPath -StageTestPlugins -CopyOrtBeside
}

# PostBuild for Release, before the driver's package step: the DLL closure CPack installs, then the proof of its install tree.
function Complete-AccelerantReleaseBuild {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][pscustomobject]$Row)
    $context = $Product.Context
    $release = $Row.BuildPath
    Copy-BuildMediaRuntime -Context $context -BuildRoot $release
    # Everything the engine imports transitively that a clean machine lacks.
    $packageDlls = Join-Path $release 'package-dlls'
    New-Item -ItemType Directory -Force -Path $packageDlls | Out-Null
    $engine = @('AccelerANTgine.exe', 'AccelerANTgine_demo.exe', 'AccelerANTgine.dll') | ForEach-Object { Join-Path $release "bin\$_" }
    # The clang-cl presets harden (/guard:cf on the link, CON290); the chain's DLLs are not this repo's to grade.
    Assert-PeHardening -Path $engine
    $imagePlugins = @(if ($OrtVariant -ne 'cpu') { Get-ImageGStreamerPackagePlugins -Arch $TargetArch })
    $imageScanner = @(if ($OrtVariant -ne 'cpu') { Get-ImageGStreamerPackageScanner -Arch $TargetArch })
    $plugins = @(if ($OrtVariant -ne 'cpu') { Copy-ImageGStreamerPackagePlugins -Destination (Join-Path $release 'package-gst-plugins') -Plugins $imagePlugins })
    $gstBin = Get-ImageGStreamerBin
    $search = @(Get-ProductDllSearchPath -Arch $TargetArch -RuntimeBin $gstBin)
    if (@($plugins | Where-Object { (Split-Path -Leaf $_) -ieq 'gstlibav.dll' }).Count) {
        $ffmpegRoot = if ($env:FFMPEG_ROOT) { $env:FFMPEG_ROOT } else { Join-Path (Split-Path -Parent $gstBin) 'ffmpeg' }
        $ffmpegBin = Join-Path $ffmpegRoot 'bin'
        foreach ($pattern in @('avcodec-*.dll', 'avfilter-*.dll', 'avformat-*.dll', 'avutil-*.dll')) {
            if (@(Get-ChildItem -LiteralPath $ffmpegBin -Filter $pattern -File -ErrorAction SilentlyContinue).Count -eq 0) {
                throw "gstlibav.dll requires $pattern in $ffmpegBin"
            }
        }
        $search += $ffmpegBin
    }
    $closure = @(Copy-PeImportClosure -Path @($engine + $plugins + $imageScanner) -SearchDirectory $search -Destination $packageDlls -Arch $TargetArch)
    $null = Copy-ChainOrtWheelLicenses -OrtDll (Join-Path $env:ONNX_ROOT 'bin\onnxruntime.dll') -Destination $packageDlls
    Write-BuildLog -Context $context -Message "Package DLL closure ($TargetArch): $(@($closure | ForEach-Object { Split-Path $_ -Leaf }) -join ', ')"
    # The NSIS/WiX/ZIP installers pack the install tree, not bin\: G6 proves that tree first.
    $installProof = Join-Path ([System.IO.Path]::GetTempPath()) "accelerantgine-install-$([guid]::NewGuid().ToString('N'))"
    try {
        $null = Invoke-BuildExternal -Context $context -File "cmake" -Parameters @("--install", $release, "--prefix", $installProof, "--config", $Row.Configuration)
        $null = Assert-ChainOrtTree -Root $installProof -OrtDirectory (Join-Path $installProof "bin")
    } finally { Remove-Item -LiteralPath $installProof -Recurse -Force -ErrorAction SilentlyContinue }
}

# PostBundle: the chain ORT, its wheel's license texts and the notices in the bundle and in every installer CPack made.
function Assert-AccelerantBundle {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][pscustomobject]$Bundle)
    $portable = $Bundle
    $null = Assert-ChainOrtTree -Root $portable.Bundle -OrtDirectory (Join-Path $portable.Bundle 'bin')
    $ortLicenses = Join-Path $Product.Rows[$Product.ProductRow].BuildPath 'package-dlls\licenses\onnxruntime'
    Assert-OrtWheelLicensesInPackage -Path $portable.Bundle -LicenseDirectory $ortLicenses -Format archive
    $zipFiles = @(Get-InstallerPackagePath -PackageDir $portable.Packages -Installer $portable.Installers -Like '*.zip' `
            -Failure 'CPack produced no ZIP for ONNX license verification')
    foreach ($zip in $zipFiles) {
        Assert-OrtWheelLicensesInPackage -Path $zip -LicenseDirectory $ortLicenses `
            -Format archive -ArchivePrefix ([IO.Path]::GetFileNameWithoutExtension($zip))
    }
    Assert-InstallerNotice -Bundle $portable.Bundle -PackageDir $portable.Packages -Installer $portable.Installers
    Assert-GpuCandidatePackage -Bundle $portable.Bundle -PackageDir $portable.Packages
}

# StageTests: what the suites load at run time beside them, since no import walk from the suites reaches it; returns the copies.
function Add-AccelerantStagedRuntime {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][string]$TestsDir, [string[]]$SearchDirectory = @())
    $tests = $TestsDir
    $release = $Product.Rows[$Product.ProductRow].BuildPath
    $genai = Copy-ChainGenaiBeside -Destination $tests
    # GenAI is loaded at run time, so the suites' import walk never reaches the CRT it needs itself.
    $closure = @($genai) + @(Copy-PeImportClosure -Path @($genai) -SearchDirectory $SearchDirectory -Destination $tests -Arch $Product.Arch)
    # The suites look for the configure-time GenAI test model beside themselves once its build path is gone.
    Copy-Item -LiteralPath (Join-Path $release 'test-models') -Destination $tests -Recurse -Force
    # GStreamer looks for plugins in <flat dir>\lib\gstreamer-1.0; their own imports join the closure beside the suites.
    Copy-ImageGStreamerTestPlugins -Context $Product.Context -BuildRoot $tests
    $plugins = @(Get-ChildItem -LiteralPath (Join-Path $tests 'lib\gstreamer-1.0') -Filter '*.dll' -File | ForEach-Object FullName)
    if ($plugins.Count) {
        $closure += @(Copy-PeImportClosure -Path $plugins -SearchDirectory $SearchDirectory -Destination $tests -Arch $Product.Arch)
    }
    return $closure
}

function Initialize-MsixStaging {
    param([Parameter(Mandatory)][string]$StagingRoot, [Parameter(Mandatory)][string]$LogoSource, [Parameter(Mandatory)][string]$DistDir)
    # Invoke-MsixPackage never clears the staging tree, so the extra assets placed here survive.
    if (Test-Path $StagingRoot) { Remove-Item $StagingRoot -Recurse -Force }
    if ($OrtVariant -ne 'cpu') {
        $bundlePlugins = Join-Path $DistDir 'bundle\lib\gstreamer-1.0'
        Assert-BuildPath -Path $bundlePlugins -PathType Container -Failure "Missing bundled GStreamer plugins: $bundlePlugins"
        $stagingLib = Join-Path $StagingRoot 'lib'
        New-Item -ItemType Directory -Path $stagingLib -Force | Out-Null
        Copy-Item -LiteralPath $bundlePlugins -Destination $stagingLib -Recurse -Force
    }
    $stagingAssets = Join-Path $StagingRoot "Assets"
    New-Item -ItemType Directory -Path $stagingAssets -Force | Out-Null
    foreach ($extraAsset in @("SmallTile.png", "LargeTile.png", "SplashScreen.png")) {
        Copy-Item $LogoSource -Destination (Join-Path $stagingAssets $extraAsset) -Force
    }
}

# MsixStage: the bundle's bin\ whole as the payload, since without the chain ORT a client loads System32's Windows ML copy.
function New-AccelerantMsixStage {
    param([Parameter(Mandatory)][pscustomobject]$Product)
    $Workspace = $Product.Workspace
    # Intermediates stay in the build tree: dist\windows-<arch> is uploaded whole, so it holds products only.
    $msixWork = Join-Path $Product.Rows[$Product.ProductRow].BuildPath "msix"
    $stagingRoot = Join-Path $msixWork "staging"
    Initialize-MsixStaging -StagingRoot $stagingRoot -LogoSource (Join-Path $Workspace "images\logo.png") -DistDir $Product.DistDir

    $payloadDir = Join-Path $msixWork "payload"
    if (Test-Path $payloadDir) { Remove-Item $payloadDir -Recurse -Force }
    New-Item -ItemType Directory -Path $payloadDir -Force | Out-Null
    $bundleBin = Join-Path $Product.DistDir "bundle\bin"
    Copy-Item -LiteralPath @(Get-ChildItem -LiteralPath $bundleBin -File | Where-Object { $_.Extension -in '.exe', '.dll' } | ForEach-Object FullName) -Destination $payloadDir
    $null = Assert-ChainOrtTree -Root $payloadDir
    $payloadExtra = @(Get-ChildItem -LiteralPath $payloadDir -Filter '*.dll' -File | ForEach-Object FullName)
    $demo = Join-Path $payloadDir 'AccelerANTgine_demo.exe'
    if (-not (Test-Path -LiteralPath $demo -PathType Leaf)) { throw 'Missing packaged inference demo.' }
    $payloadExtra += $demo
    if ($OrtVariant -ne 'cpu') { $payloadExtra += Join-Path $payloadDir 'gst-plugin-scanner.exe' }
    $bundleModels = Join-Path $bundleBin 'models'
    if (-not (Test-Path -LiteralPath $bundleModels -PathType Container)) { throw 'Missing packaged demo model directory.' }
    $payloadExtra += $bundleModels
    $licenseSource = Join-Path $Workspace 'LICENSE'
    $payloadExtra += Copy-PackageLicense -Path $licenseSource -Destination $payloadDir
    $ortLicenses = Copy-ChainOrtWheelLicenses -OrtDll (Join-Path $payloadDir 'onnxruntime.dll') -Destination $payloadDir
    # The payload is the bundle's bin\, so the bundle's notices describe it.
    $bundleLicenses = Join-Path $Product.DistDir "bundle\licenses"
    $bundleNotices = Join-Path $bundleLicenses 'THIRD-PARTY-NOTICES.txt'
    Copy-Item -LiteralPath @('THIRD-PARTY-NOTICES.txt', 'third-party-inventory.json', 'third-party' | ForEach-Object { Join-Path $bundleLicenses $_ }) `
        -Destination (Join-Path $payloadDir 'licenses') -Recurse -Force -ErrorAction Stop
    $payloadExtra += Join-Path $payloadDir 'licenses'
    $script:MsixLicenses = @{ License = $licenseSource; Ort = $ortLicenses; Notices = $bundleNotices }
    return @{ StagingDir = $stagingRoot; ExePath = (Join-Path $payloadDir 'AccelerANTgine.exe'); ExtraFiles = $payloadExtra }
}

# MsixVerify: the finished MSIX must carry the project license, the chain ORT's texts and the bundle's notices.
function Assert-AccelerantMsix {
    param([Parameter(Mandatory)][pscustomobject]$Product, [Parameter(Mandatory)][string]$Msix)
    $msixFile = $Msix
    if (-not $script:MsixLicenses) { throw 'No MSIX payload was staged, so its license sources are unknown' }
    $licenseSource = $script:MsixLicenses.License
    $licenseVerifier = Join-Path $Product.Workspace 'third_party\ANTfrastructure\linux\scripts\verify_package_license.py'
    Invoke-BuildExternal -Context $Product.Context -File 'python' -Parameters @($licenseVerifier, $msixFile, '--require', "LICENSE=$licenseSource") | Out-Null
    Assert-OrtWheelLicensesInPackage -Path $msixFile -LicenseDirectory $script:MsixLicenses.Ort -Format archive
    Assert-PackageLicense -Path $msixFile -Pattern 'licenses/THIRD-PARTY-NOTICES.txt' -LicensePath $script:MsixLicenses.Notices
    Assert-GpuCandidatePackage -Bundle (Join-Path $Product.DistDir "bundle") -PackageDir (Join-Path $Product.DistDir "packages") -MsixPath $msixFile
}

Export-ModuleMember -Function Initialize-AccelerantBuild, Get-AccelerantReleaseConfigureArgs, Copy-AccelerantTestRuntime, Complete-AccelerantReleaseBuild,
    Assert-AccelerantBundle, Add-AccelerantStagedRuntime, New-AccelerantMsixStage, Assert-AccelerantMsix
