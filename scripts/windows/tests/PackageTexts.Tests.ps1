#requires -Version 7.0
# Runs the hooks' own license checks on a small bundle and MSIX; the hub's driver compares the bundle with the ZIP, the MSI and the setup.
BeforeAll {
  $hub = Join-Path $PSScriptRoot '../../../third_party/ANTfrastructure/windows/scripts'
  foreach ($name in 'WindowsMsix.Common', 'WindowsCrossBundle.Common', 'WindowsMsiLicense.Common', 'WindowsSourceOffer.Common', 'WindowsSourceOffer.Build') {
    Import-Module (Join-Path $hub "modules/$name.psm1") -Global -DisableNameChecking -ErrorAction Stop
  }
  # The harness has a Describe and an It of its own, so only the named functions come in.
  Import-Module (Join-Path $hub 'tests/TestHarness.psm1') -Function Get-TestPython, Write-TestFileTree -ErrorAction Stop
  Import-Module (Join-Path $hub 'tests/WindowsPackageArchive.Fixture.psm1') -Function New-TestPackageArchive -ErrorAction Stop
  Import-Module (Join-Path $hub 'tests/WindowsSourceOffer.Fixture.psm1') -Function New-SourceOfferFixture -ErrorAction Stop
  Import-Module (Join-Path $PSScriptRoot '../modules/Accelerant.BuildHooks.psm1') -Force -DisableNameChecking
  # The hooks find it in the build image; here the step that calls it is mocked.
  function global:Assert-ChainOrtTree { param($Root, $OrtDirectory) }
  $script:python = Get-TestPython
  $script:bundleTexts = 'licenses/THIRD-PARTY-NOTICES.txt', 'licenses/third-party/crate-one/LICENSE', 'licenses/onnxruntime/LICENSE',
    'licenses/onnxruntime/ThirdPartyNotices.txt', 'licenses/msvc-runtime/Redist.txt'

  # A finished bundle, the wheel's texts it was built from, and the product as the hub's driver describes it.
  function New-BundleProduct([string]$Root) {
    $files = [ordered]@{ 'work/LICENSE' = 'project terms'; 'work/images/logo.png' = 'logo'; 'dist/bundle/share/licenses/AccelerANTgine/LICENSE' = 'project terms' }
    foreach ($text in $script:bundleTexts) { $files["dist/bundle/$text"] = "text of $text" }
    foreach ($text in 'LICENSE', 'ThirdPartyNotices.txt') { $files["build/package-dlls/licenses/onnxruntime/$text"] = "text of licenses/onnxruntime/$text" }
    foreach ($binary in 'AccelerANTgine.exe', 'AccelerANTgine_demo.exe', 'onnxruntime.dll', 'models/model.onnx', 'models/model.NOTICE') { $files["dist/bundle/bin/$binary"] = "content of $binary" }
    Write-TestFileTree -Root $Root -Files $files
    return [pscustomobject]@{
      Workspace = Join-Path $Root 'work'; DistDir = Join-Path $Root 'dist'; ProductRow = 'release'; Rows = @{ release = @{ BuildPath = Join-Path $Root 'build' } }
    }
  }
}

AfterAll { Remove-Item Function:Assert-ChainOrtTree -ErrorAction SilentlyContinue }

Describe 'License texts of the finished packages' {
  # A folder without FFmpeg: the image's own is on drive C:, which the Linux runner does not have.
  BeforeAll { $script:ffmpegRoot = $env:FFMPEG_ROOT; $env:FFMPEG_ROOT = Join-Path $TestDrive 'no-ffmpeg' }
  AfterAll { $env:FFMPEG_ROOT = $script:ffmpegRoot }
  BeforeEach {
    $script:product = New-BundleProduct (Join-Path $TestDrive ([guid]::NewGuid()))
    $script:bundle = [pscustomobject]@{
      Bundle = Join-Path $script:product.DistDir 'bundle'; Packages = Join-Path $script:product.DistDir 'packages'; Installers = 'app-1.0.zip', 'app-1.0.msi', 'app-1.0.exe'
    }
    Mock -ModuleName Accelerant.BuildHooks Assert-ChainOrtTree { }
    # The real check; Linux names the interpreter python3.
    Mock -ModuleName Accelerant.BuildHooks Assert-PackageLicenses { WindowsMsiLicense.Common\Assert-PackageLicenses -Path $Path -Text $Text -PythonPath $script:python *> $null }
  }

  It 'takes the runtime texts from the wheel and the project license from the repository' {
    Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle
    foreach ($text in 'licenses/onnxruntime/ThirdPartyNotices.txt', 'share/licenses/AccelerANTgine/LICENSE') {
      $path = Join-Path $script:bundle.Bundle $text; $original = [IO.File]::ReadAllBytes($path)
      Set-Content -LiteralPath $path -Value 'other terms'
      { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle } | Should -Throw '*license verification failed*' -Because "the bundle has another $text"
      [IO.File]::WriteAllBytes($path, $original)
    }
    Remove-Item -LiteralPath (Join-Path $script:bundle.Bundle 'licenses/THIRD-PARTY-NOTICES.txt')
    { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle } | Should -Throw 'The install tree lacks*'
  }

  It 'refuses a build without one of its installers, and expects no setup from a GPU build' {
    $all = $script:bundle.Installers
    foreach ($type in '.zip', '.msi', '.exe') {
      $script:bundle.Installers = @($all | Where-Object { $_ -notlike "*$type" })
      { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle } | Should -Throw "CPack produced no $type package"
    }
    Mock -ModuleName Accelerant.BuildHooks Assert-GpuCandidatePackage { }
    & (Get-Module Accelerant.BuildHooks) { $script:OrtVariant = 'nvidia' }
    try { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle }
    finally { & (Get-Module Accelerant.BuildHooks) { $script:OrtVariant = 'cpu' } }
    Should -Invoke -ModuleName Accelerant.BuildHooks Assert-GpuCandidatePackage -Exactly 1
  }

  It 'refuses a package whose FFmpeg has no source offer, and gives the release the sources of one that has' {
    $image = New-SourceOfferFixture -Dir (Join-Path $TestDrive ([guid]::NewGuid()))
    Publish-NativeSourceOffer @image
    $before = $env:FFMPEG_ROOT
    $env:FFMPEG_ROOT = $image.Root
    Mock -ModuleName Accelerant.BuildHooks Assert-PackageSourceOffer { WindowsSourceOffer.Common\Assert-PackageSourceOffer -Path $Path -Offer $Offer -PythonPath $script:python *> $null }
    try {
      $sources = Join-Path $script:bundle.Packages 'source-offer'
      Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle
      Test-Path -LiteralPath $sources | Should -BeFalse -Because 'this bundle has no FFmpeg'
      Copy-Item -LiteralPath (Join-Path $image.Root 'bin/avcodec-63.dll') -Destination (Join-Path $script:bundle.Bundle 'bin')
      { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle } | Should -Throw 'the bundle carries ffmpeg but lacks *SOURCE-OFFER.txt*'
      $offer = & (Get-Module Accelerant.BuildHooks) { param($bundle) Get-ImageFfmpegOffer -Bundle $bundle } $script:bundle.Bundle
      $copied = Copy-NativeSourceOffer @offer
      Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle
      & $script:python -I (Join-Path $hub '../../linux/scripts/06-packaging/check-source-offer.py') $sources 'ffmpeg-sources.json'
      $LASTEXITCODE | Should -Be 0 -Because 'the release must carry every file that the offer names'
      Set-Content -LiteralPath (Join-Path $script:bundle.Bundle ($copied -like '*SOURCE-OFFER.txt')[0]) -Value 'another offer'
      { Assert-AccelerantBundle -Product $script:product -Bundle $script:bundle } | Should -Throw '*license verification failed*'
    } finally { $env:FFMPEG_ROOT = $before }
  }

  It 'puts the whole licenses folder into the MSIX and finds every text there again' {
    $stage = New-AccelerantMsixStage -Product $script:product
    # The packager puts the program and each extra file at the root of the package.
    $root = New-Item -ItemType Directory -Path (Join-Path $TestDrive 'msix-root')
    Copy-Item -LiteralPath (@($stage.ExePath) + $stage.ExtraFiles) -Destination $root -Recurse
    $msix = @{ Root = $root.FullName; Path = Join-Path $TestDrive 'app.msix' }
    Assert-AccelerantMsix -Product $script:product -Msix (New-TestPackageArchive @msix)
    foreach ($lost in $script:bundleTexts + 'LICENSE' + 'models/model.NOTICE') {
      $package = New-TestPackageArchive @msix -Drop $lost
      { Assert-AccelerantMsix -Product $script:product -Msix $package } | Should -Throw '*license verification failed*' -Because "the MSIX lacks $lost"
    }
  }
}
