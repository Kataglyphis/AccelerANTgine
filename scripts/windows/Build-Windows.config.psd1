# The hub's Invoke-CmakeProductBuild.ps1 reads this; every key: third_party/ANTfrastructure/docs/cmake-product-build.md.
@{
  Build = @{
    LogDir       = 'logs'
    # Outside the mounted workspace, then synced back: the mount is slow for a build tree.
    FastBuildDir = 'C:\kataglyphis_fast_build'
    LlvmBinPath  = 'C:\Program Files\LLVM\bin'
    Order        = @('clangcl-debug', 'clangcl-profile', 'clangcl-release')
    ProductRow   = 'clangcl-release'
    # Debug's aarch64 ASan runtime exists since 2026-10-03; Profile's benchmarks run on the host, which has the model.
    CrossConfigurations = @('clangcl-debug', 'clangcl-release')
    CrossConfigureArgs  = @('Corrosion')
    # The other gates report: a red clang-tidy or Debug test still lets Release package for the host and arm64 runs.
    CriticalGates = @('Format')
    Toolchain = @{
      Tools = @{ clang = @('--version'); cmake = @('--version') }
    }

    # Each *Env variable overrides its row; Configuration 'Debug' is load-bearing, it makes the hub stage the ASan runtime DLLs.
    Configurations = @{
      'clangcl-debug' = @{
        BuildDir      = 'build-clangcl-debug'
        BuildDirEnv   = 'BUILD_DIR_CLANGCL'
        Preset        = 'x64-ClangCL-Windows-Debug'
        PresetEnv     = 'PRESET_CLANGCL_DEBUG'
        Configuration = 'Debug'
        ConfigureArgs = @('-Dmyproject_ENABLE_CPPCHECK=OFF', '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON')
      }
      'clangcl-profile' = @{
        BuildDir      = 'build-clangcl-profile'
        BuildDirEnv   = 'BUILD_DIR_PROFILE'
        Preset        = 'x64-ClangCL-Windows-Profile'
        PresetEnv     = 'CLANG_PROFILE_PRESET'
        Configuration = 'RelWithDebInfo'
        ConfigureArgs = @('-Dmyproject_ENABLE_CPPCHECK=OFF', '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON')
      }
      'clangcl-release' = @{
        BuildDir      = 'build-clangcl-release'
        BuildDirEnv   = 'BUILD_DIR_RELEASE'
        Preset        = 'x64-ClangCL-Windows-Release'
        PresetEnv     = 'PRESET_CLANGCL_RELEASE'
        Configuration = 'Release'
        # Only this row cleans, since a package must inherit nothing.
        CleanBuildRoot = $true
        ConfigureArgs = @('-Dmyproject_ENABLE_CPPCHECK=OFF', '-DENABLE_WIX_PACKAGING=ON', '-DKATAGLYPHIS_PACKAGE_DEMO_MODEL=ON')
      }
    }
  }

  # In place, where the Linux gates only check; .venv holds the step's own CMake files.
  Format = @{
    Mode = 'rewrite'
    CmakeExcludePattern = @('\\\.venv\\')
  }

  # Disables go on Checks, not the shared .clang-tidy; only the compiler's own clang-tidy reads its BMIs (AGENTS.md section 4).
  ClangTidy = @{
    Row = 'clangcl-debug'
    Extension = @('.cpp', '.cc', '.cxx', '.ixx', '.cppm', '.mxx')
    Checks = @('-checks=-readability-convert-member-functions-to-static,-readability-redundant-declaration,-misc-const-correctness,-google-explicit-constructor,-hicpp-explicit-conversions')
    PreferCompilerTidy = $true
    FallbackModuleImportPattern = '(?m)^\s*((export\s+)?import\s+[\w.:<>"/]+|module\s+[\w.:]+)\s*;'
  }

  # The hub logs sanitizer reports to files beside the tests; a later log_path wins, so they reach ctest's output.
  Tests = @{ Row = 'clangcl-debug'; AsanOptions = 'log_path=stderr' }
  # -Coverage: the engine DLL is what the suites exercise; Test\ and the fetched deps are not this repository's code.
  Coverage = @{
    ConfigureArgs = @('-Dmyproject_ENABLE_COVERAGE=ON')
    Objects       = @('AccelerANTgine.dll', 'commitTestSuite.exe', 'compileTestSuite.exe')
    IgnoreRegex   = '(third_party|_deps|[\\/]Test[\\/])'
  }

  # -PgoTrain: Release built instrumented runs the perf suite, the engine's hot paths; a normal Release build reads the profile.
  Pgo = @{
    Row           = 'clangcl-release'
    Profile       = 'pgo\AccelerANTgine.profdata'
    ConfigureArgs = @('-DBUILD_TESTING=ON', '-DKATAGLYPHIS_RELEASE_TESTS=ON')
    Train         = @(
      @{ Exe = 'perfTestSuite.exe'; Args = @('--benchmark_min_time=0.2s') }
    )
  }

  # The installers pack the install tree, so a DLL the closure has to add is one they would all lack.
  Bundle = @{ RequireCompleteInstall = $true }

  StageTests = @{
    ConfigureArgs = @('-DBUILD_TESTING=ON', '-DKATAGLYPHIS_RELEASE_TESTS=ON')
    # The build's own bin first, so a suite that imports the engine gets this build's AccelerANTgine.dll.
    SearchBuildBin = $true
    # The fuzz suite runs in FuzzTest's unit mode (a gtest binary); the benchmarks count by exit code, kept short.
    Suites = @(
      # Exact skips (owner D2): the Windows image has no webrtcsink, and the bundled GStreamer names its own scanner.
      @{
        Row = 'clangcl-release'; Exe = 'commitTestSuite.exe'; Kind = 'gtest'; MissingHint = 'KATAGLYPHIS_RELEASE_TESTS did not take'
        AllowedSkips = @(
          'WebRtcStreamer.StopFromInsideACallbackIsRefused'
          'WebRtcStreamer.ConfiguresATestPatternStream'
          'WebRtcStreamer.ConfiguresAFileStream'
          'WebRtcStreamer.AStartWithoutASignallingServerEndsInAnErrorThatStaysUntilStop'
          'WebRtcStreamer.FactoriesConfigureTheirSources'
          'WebRtcStreamer.AConfigFileDrivesTheFactory'
          'GStreamerRuntime.TheScannerFailureIsSeenWhicheverClassInitialisesFirst'
        )
      }
      @{ Row = 'clangcl-release'; Exe = 'compileTestSuite.exe'; Kind = 'gtest'; AllowedSkips = @(); MissingHint = 'KATAGLYPHIS_RELEASE_TESTS did not take' }
      @{ Row = 'clangcl-release'; Exe = 'fuzzTestSuite.exe'; Kind = 'gtest'; AllowedSkips = @(); MissingHint = 'KATAGLYPHIS_RELEASE_TESTS did not take' }
      @{
        Row = 'clangcl-release'; Exe = 'perfTestSuite.exe'; Kind = 'exitcode'; MissingHint = 'KATAGLYPHIS_RELEASE_TESTS did not take'
        Args = @('--benchmark_min_time=0.05s', '--benchmark_out=results.json', '--benchmark_out_format=json')
      }
    )
    # The Debug (ASan) suite cannot run in the container on a cross build; it rides along with the runner's debug CRT.
    DebugSuite = @{ Row = 'clangcl-debug'; Suite = 'commitTestSuite.exe'; Name = 'commitTestSuite-debug.exe' }
    # The detector benchmarks read the lock-verified model beside the suite once the configure path is gone.
    Files = @('models/deim_dfine_n_coco.onnx')
  }

  Msix = @{
    ManifestTemplate = 'packaging/msix/AppxManifest.template.xml'
    Logo = 'images/logo.png'
    Values = @{
      Name = 'AccelerANTgine'
      Publisher = 'CN=Kataglyphis'
      DisplayName = 'Kataglyphis C++ Inference'
      PublisherDisplayName = 'Kataglyphis'
      Description = 'High-performance C++ inference engine with ONNXRuntime and WebRTC streaming'
    }
    ExeRelPath = '{Name}.exe'
    FileName = '{Name}_{Version}_{PackageArch}{VariantSuffix}.msix'
    Tokens = @{
      '__PACKAGE_NAME__' = '{Name}'
      '__PUBLISHER__' = '{Publisher}'
      '__VERSION__' = '{Version}'
      '__ARCH__' = '{PackageArch}'
      '__DISPLAY_NAME__' = '{DisplayName}'
      '__PUBLISHER_DISPLAY_NAME__' = '{PublisherDisplayName}'
      '__DESCRIPTION__' = '{Description}'
      '__EXECUTABLE__' = '{ExeRelPath}'
    }
  }

  Hooks = @{
    Validate = 'Initialize-AccelerantBuild'
    PreConfigure = @{ 'clangcl-release' = 'Get-AccelerantReleaseConfigureArgs' }
    PostBuild = @{
      'clangcl-debug' = 'Copy-AccelerantTestRuntime'
      'clangcl-profile' = 'Copy-AccelerantTestRuntime'
      'clangcl-release' = 'Complete-AccelerantReleaseBuild'
    }
    PostBundle = 'Assert-AccelerantBundle'
    StageTests = 'Add-AccelerantStagedRuntime'
    MsixStage = 'New-AccelerantMsixStage'
    MsixVerify = 'Assert-AccelerantMsix'
    HubModules = @('WindowsMediaRuntime.Common', 'WindowsOnnx.Common', 'WindowsOrtProvenance.Common', 'WindowsOrtPayload.Common', 'WindowsCrossBundle.Common', 'WindowsMsiLicense.Common', 'WindowsOrtLicense.Common',
      'WindowsSourceOffer.Common')
  }
}
