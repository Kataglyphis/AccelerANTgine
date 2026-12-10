set(CMAKE_CXX_CLANG_TIDY "")
set(CMAKE_C_CLANG_TIDY "")

include(FetchContent)

# Directory options, not CMAKE_CXX_FLAGS: try_compile checks run unoptimised, where _FORTIFY_SOURCE warns.
if(TARGET myproject_dependency_hardening)
  get_target_property(_dependency_hardening_options myproject_dependency_hardening INTERFACE_COMPILE_OPTIONS)
  get_target_property(_dependency_hardening_definitions myproject_dependency_hardening INTERFACE_COMPILE_DEFINITIONS)
  add_compile_options(${_dependency_hardening_options})
  add_compile_definitions(${_dependency_hardening_definitions})
endif()

# SYSTEM for GCC and clang (its pedantic and conversion warnings are not ours); clang-cl misparses function_ref.h so.
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set(_absl_system "")
else()
  set(_absl_system SYSTEM)
endif()
FetchContent_Declare(
  abseil-cpp
  GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
  # Must stay >= the absl_TAG in FUZZTEST/cmake/BuildDependencies.cmake: this
  # declaration wins, and an older Abseil lacks e.g. absl::random_mocking_access.
  # renovate: datasource=github-tags depName=abseil/abseil-cpp versioning=loose
  GIT_TAG 20260817.0
  ${_absl_system})

set(ABSL_USE_CXX_EXCEPTIONS
    OFF
    CACHE BOOL "Disable exceptions in Abseil." FORCE)

set(ABSL_PROPAGATE_CXX_STD
    ON
    CACHE BOOL "Use C++ standard from Abseil." FORCE)

# NOTE: no /MT forcing here — clang-cl ASAN uses clang_rt.asan_dynamic (dynamic
# CRT compatible). abseil does NOT follow the project's runtime on its own: it
# sets CMAKE_MSVC_RUNTIME_LIBRARY in its own scope (debug CRT in a Debug build),
# so the end of this file pins every third-party target to the project's.
FetchContent_MakeAvailable(abseil-cpp)

# include google test to project
if(BUILD_TESTING)
  # A googletest bump moves the URL and its hash together; Renovate refuses to move a hashed archive alone.
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
    URL_HASH SHA256=63b9c77751a5b8f492486005f67533fdc58682b67476fcb91650be5958d5195a)
  set(gtest_force_shared_crt
      ON
      CACHE BOOL "" FORCE)
  # A Release tree with tests (KATAGLYPHIS_RELEASE_TESTS) is also the packaged one; gtest must not land in it.
  set(INSTALL_GTEST
      OFF
      CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endif()
# For Windows: Prevent overriding the parent project's compiler/linker settings

# We will not need to test benchmark lib itself.
set(BENCHMARK_ENABLE_TESTING
    OFF
    CACHE BOOL "Disable benchmark testing as we don't need it.")
# We will not need to test benchmark lib itself.
set(BENCHMARK_INSTALL_DOCS
    OFF
    CACHE BOOL "Disable benchmark testing as we don't need it.")
# We will not need to install benchmark since we link it statically.
set(BENCHMARK_ENABLE_INSTALL
    OFF
    CACHE BOOL "Disable benchmark install to avoid overwriting vendor install.")
set(BENCHMARK_USE_BUNDLED_GTEST
    OFF
    CACHE BOOL "Disable the bundled GTest usage.")

# Avoid failing feature checks for regex backends in cross/CI builds.
# Google Benchmark will compile with POSIX regex on Linux and does not require
# runtime feature checks for our use-case (no benchmark tests are built).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(HAVE_POSIX_REGEX
      ON
      CACHE BOOL "Force POSIX regex for Google Benchmark" FORCE)
endif()

add_subdirectory(GOOGLE_BENCHMARK)

# Release too under KATAGLYPHIS_RELEASE_TESTS: the arm64 cross lane runs the fuzz suite in unit mode on windows-11-arm.
if(BUILD_TESTING
   AND (CMAKE_BUILD_TYPE STREQUAL "Debug" OR KATAGLYPHIS_RELEASE_TESTS)
   AND CMAKE_CXX_COMPILER_ID MATCHES ".*Clang"
   AND (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR WIN32))
  message(STATUS "Adding FuzzTest")

  # Off except in the KATAGLYPHIS_FUZZING_MODE tree: beside the project's own ASan it recursed on arm64 (cab3934).
  set(FUZZTEST_FUZZING_MODE
      ${KATAGLYPHIS_FUZZING_MODE}
      CACHE BOOL "" FORCE)
  set(RE2_INSTALL
      OFF
      CACHE BOOL "Disable RE2 install rules for the vendored FuzzTest dependency graph" FORCE)
  if(WIN32)
    set(FUZZTEST_BUILD_GRAMMAR_TOOLS
        OFF
        CACHE BOOL "Disable optional FuzzTest grammar/codegen tools on Windows" FORCE)
    # Newer FUZZTEST fetches the ANTLR runtime unconditionally. ANTLR's
    # WITH_STATIC_CRT defaults ON, which flips CMAKE_MSVC_RUNTIME_LIBRARY to the
    # static (Debug) CRT and poisons its objects vs our /MD world — keep it on
    # the dynamic CRT and skip its own gtest-based test executable entirely.
    set(WITH_STATIC_CRT
        OFF
        CACHE BOOL "Use the dynamic CRT for the vendored ANTLR runtime" FORCE)
    set(ANTLR_BUILD_CPP_TESTS
        OFF
        CACHE BOOL "Skip ANTLR runtime's own tests" FORCE)
    set(ANTLR_BUILD_SHARED
        OFF
        CACHE BOOL "Static-only vendored ANTLR runtime (no shared lib to build or install)" FORCE)
  endif()

  # FUZZTEST currently expects older Abseil headers/token annotations that are
  # no longer provided by the pinned top-level Abseil snapshot. Keep the
  # compatibility layer project-owned instead of editing the submodule.
  set(_fuzztest_absl_compat_dir "${CMAKE_SOURCE_DIR}/cmake/fuzztest_compat")
  get_directory_property(_saved_external_include_dirs INCLUDE_DIRECTORIES)
  include_directories(BEFORE "${_fuzztest_absl_compat_dir}")
  # EXCLUDE_FROM_ALL also drops its install rules (ANTLR's names a runtime nobody builds) from the packaged Release tree.
  add_subdirectory(FUZZTEST EXCLUDE_FROM_ALL)
  set_directory_properties(PROPERTIES INCLUDE_DIRECTORIES "${_saved_external_include_dirs}")

  # Newer FUZZTEST adds its grammar-codegen tooling unconditionally (the former
  # FUZZTEST_BUILD_GRAMMAR_TOOLS switch is gone), dragging in an ANTLR runtime
  # that does not compile under clang-cl. Our fuzz targets do not use grammar
  # domains, so keep those targets out of the default/install build graph.
  # json_grammar runs the generator at build time, which a cross build cannot execute; only FuzzTest's own tests use it.
  if(TARGET json_grammar)
    set_target_properties(json_grammar PROPERTIES EXCLUDE_FROM_ALL TRUE)
  endif()
  foreach(_grammar_target antlr4_static antlr4_shared grammar_domain_code_generator)
    if(TARGET ${_grammar_target})
      set_target_properties(${_grammar_target} PROPERTIES EXCLUDE_FROM_ALL TRUE)
      if(MSVC)
        # ANTLR's ProfilingATNSimulator.cpp relies on <chrono> arriving
        # transitively; make it explicit so clang-cl builds are deterministic.
        target_compile_options(${_grammar_target} PRIVATE /FIchrono)
      endif()
    endif()
  endforeach()

  # ANTLR's install rule references LICENSE.txt two directory levels above its
  # source (a monorepo-layout assumption) which resolves to the build root when
  # fetched standalone — stage the file where the install script looks for it.
  if(EXISTS "${CMAKE_BINARY_DIR}/_deps/antlr_cpp-src/LICENSE.txt" AND NOT EXISTS "${CMAKE_BINARY_DIR}/LICENSE.txt")
    file(COPY_FILE "${CMAKE_BINARY_DIR}/_deps/antlr_cpp-src/LICENSE.txt" "${CMAKE_BINARY_DIR}/LICENSE.txt")
  endif()

  # FuzzTest public headers still rely on the compatibility overlay, so expose
  # it to external consumers like our own first_fuzz_test target as well.
  if(TARGET fuzztest_fuzztest)
    target_include_directories(fuzztest_fuzztest INTERFACE "${_fuzztest_absl_compat_dir}")
  endif()
  if(TARGET fuzztest_fuzztest_core)
    target_include_directories(fuzztest_fuzztest_core INTERFACE "${_fuzztest_absl_compat_dir}")
  endif()
endif()

FetchContent_Declare(
  GSL
  GIT_REPOSITORY "https://github.com/microsoft/GSL"
  # renovate: datasource=github-tags depName=microsoft/GSL
  GIT_TAG "v5.0.1")
FetchContent_MakeAvailable(GSL)

if(myproject_DISABLE_EXCEPTIONS)
  set(SPDLOG_NO_EXCEPTIONS
      ON
      CACHE BOOL "Disable SPDLOG exceptions.")
endif()
# set spdlog options before adding it
set(SPDLOG_BUILD_EXAMPLES
    OFF
    CACHE BOOL "Disable spdlog examples" FORCE)
set(SPDLOG_BUILD_TESTS
    OFF
    CACHE BOOL "Disable spdlog tests" FORCE)
set(SPDLOG_BUILD_BENCH
    OFF
    CACHE BOOL "Disable spdlog bench" FORCE)
set(SPDLOG_INSTALL
    OFF
    CACHE BOOL "Disable spdlog install" FORCE)
set(SPDLOG_FMT_EXTERNAL
    OFF
    CACHE BOOL "Use external fmt" FORCE)

add_subdirectory(SPDLOG)
# PIC and hidden: spdlog is linked into libAccelerANTgine.so, whose own symbols are hidden too (Src/CMakeLists.txt).
set_target_properties(
  spdlog
  PROPERTIES POSITION_INDEPENDENT_CODE ON
             CXX_VISIBILITY_PRESET hidden
             VISIBILITY_INLINES_HIDDEN ON)

set(NLOHMANN_JSON_BUILD_MODULES
    ON
    CACHE BOOL "" FORCE)
add_subdirectory(NLOHMANN_JSON)

if(TARGET nlohmann_json_modules)
  # NOTE: no static-CRT override under ASAN — module BMIs re-emit their
  # detect_mismatch directives into every importer, so a /MT BMI poisons all
  # /MD objects. clang-cl ASAN uses the dynamic runtime (-shared-libsan).
  # Ensure the module BMI is compiled with flags compatible with the project.
  # myproject_options propagates exception settings (/EHs- or -fno-exceptions),
  # sanitizer flags, etc. Without this, the BMI is built with exceptions enabled
  # while the project disables them, causing configuration-mismatch errors.
  if(TARGET myproject_options)
    target_link_libraries(nlohmann_json_modules PUBLIC myproject_options)
  endif()
  if(myproject_DISABLE_EXCEPTIONS)
    target_compile_definitions(nlohmann_json_modules PUBLIC JSON_NOEXCEPTION)
  endif()
  # -pthread belongs in this list for exactly the reason the note above gives:
  # a BMI records the configuration it was built with, and an importer that
  # disagrees is rejected. Src/CMakeLists.txt adds -pthread PUBLIC to the
  # library on Unix, but that reaches nlohmann_json_modules' CONSUMERS, not
  # the module target itself - it is a dependency, compiled first and without
  # the flag. The Linux lane therefore died with
  #   error: POSIX thread support was disabled in precompiled file
  #          '.../nlohmann.json.pcm'
  #   error: precompiled file '...pcm' cannot be loaded due to a
  #          configuration mismatch with the current compilation
  # followed by a wall of "use of undeclared identifier 'nlohmann'" in
  # config_loader.cpp. Same guard as the consumer side, so the two agree.
  if(UNIX AND NOT APPLE)
    target_compile_options(nlohmann_json_modules PUBLIC -pthread)
    target_link_options(nlohmann_json_modules PUBLIC -pthread)
  endif()
  target_compile_features(nlohmann_json_modules PUBLIC cxx_std_23)
  # GCC 16's _mm_loadl_epi64 fails UBSan's alignment check in nlohmann's vector scan, an unaligned load by design.
  if(myproject_ENABLE_SANITIZER_UNDEFINED AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_definitions(nlohmann_json_modules PUBLIC JSON_NO_SIMD)
  endif()
  # PIC: GCC bakes a module-instantiated thread_local's TLS model into the CMI
  # (AGENTS.md § 4, "Both module targets are PIC").
  set_target_properties(nlohmann_json_modules PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

# Src/toml_config.cpp is written against tomlplusplus' result-based
# (no-exceptions) parse API, which only exists with TOML_EXCEPTIONS=0 — keep it
# off even when the project itself builds with exceptions enabled (e.g. for the
# Python bindings).
set(TOML_EXCEPTIONS
    OFF
    CACHE BOOL "Disable exceptions in tomlplusplus." FORCE)

set(TOMLPLUSPLUS_BUILD_MODULES
    ON
    CACHE BOOL "Enable C++ module support in tomlplusplus." FORCE)

add_subdirectory(tomlplusplus)

if(TARGET tomlplusplus_modules)
  # NOTE: no static-CRT override under ASAN — see nlohmann_json_modules above.
  if(TARGET myproject_options)
    target_link_libraries(tomlplusplus_modules PUBLIC myproject_options)
  endif()
  # 32, not tomlplusplus's 128: its parser recurses per level, and 89 arrays ran a fuzz run past the stack limit.
  target_compile_definitions(tomlplusplus_modules PUBLIC TOML_EXCEPTIONS=0 TOML_MAX_NESTED_VALUES=32)
  # -pthread, for the same reason as nlohmann_json_modules above — a BMI
  # records the configuration it was built with and is rejected by importers
  # that disagree. These are the only two module targets in the tree; both
  # need every flag the importing TUs carry.
  if(UNIX AND NOT APPLE)
    target_compile_options(tomlplusplus_modules PUBLIC -pthread)
    target_link_options(tomlplusplus_modules PUBLIC -pthread)
  endif()
  target_compile_features(tomlplusplus_modules PUBLIC cxx_std_23)
  # PIC, for the same reason as nlohmann_json_modules above.
  set_target_properties(tomlplusplus_modules PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

if(KATAGLYPHIS_BUILD_PYTHON_BINDINGS)
  # find_package(Python) happens in the top-level CMakeLists so the Python_*
  # variables are visible in every directory (nanobind's helper functions read
  # them from the caller's scope, e.g. in Bindings/python).
  add_subdirectory(nanobind)
endif()

# A lower bound, not a pin: `cargo install --version` reads 1.0.205 as ^1.0.205; Src/rusty_code's and OxidANT's Cargo.lock hold the cxx it must match.
set(CXXBRIDGE_CMD_VERSION
    # renovate: datasource=crate depName=cxxbridge-cmd versioning=semver
    "1.0.206"
    CACHE STRING "Lower bound for cxxbridge-cmd; cargo install resolves it as a caret range")

# A commit, not v0.6.1: that tag lacks the CARGO_HOME and cxxbridge-cmd fixes; move to the first tag after it.
FetchContent_Declare(
  Corrosion
  GIT_REPOSITORY https://github.com/corrosion-rs/corrosion.git
  GIT_TAG c4786e7ae2d5ade784aca29448df362c874ed04e)
FetchContent_MakeAvailable(Corrosion)

find_program(CXXBRIDGE cxxbridge PATHS "$ENV{HOME}/.cargo/bin/")
if(CXXBRIDGE STREQUAL "CXXBRIDGE-NOTFOUND")
  message(
    "Could not find cxxbridge, trying to install with `cargo install cxxbridge-cmd --version ${CXXBRIDGE_CMD_VERSION}`")
  find_program(CARGO cargo PATHS "$ENV{HOME}/.cargo/bin/")
  if(CARGO STREQUAL "CARGO-NOTFOUND")
    message(FATAL_ERROR "Requires cargo available in path, install via rustup https://rustup.rs/")
  endif()
  execute_process(COMMAND ${CARGO} install cxxbridge-cmd --version ${CXXBRIDGE_CMD_VERSION} --locked)
  find_program(CXXBRIDGE cxxbridge PATHS "$ENV{HOME}/.cargo/bin/")
endif()

# One MSVC runtime for every dependency above (abseil pins its own otherwise);
# the root CMakeLists checks the whole build after this (the hub's cmake/MsvcRuntime.cmake).
kataglyphis_force_msvc_runtime("${CMAKE_CURRENT_SOURCE_DIR}")
