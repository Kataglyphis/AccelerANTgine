cmake_minimum_required(VERSION 3.31.6)

# set the project name
project(
  AccelerANTgine
  VERSION 0.0.4
  DESCRIPTION "C++23 ONNX inference engine with GStreamer and WebRTC support"
  HOMEPAGE_URL "https://jonasheinle.de/"
  LANGUAGES CXX C)

include(GNUInstallDirs)

set(AUTHOR "Jonas Heinle")
set(PROJECT_APP_ID "org.kataglyphis.accelerantgine")

set(WINDOWS_CI
    OFF
    CACHE BOOL "Enable Windows CI build options")

option(KATAGLYPHIS_BUILD_PYTHON_BINDINGS "Build Python bindings with nanobind" OFF)
if(KATAGLYPHIS_BUILD_PYTHON_BINDINGS)
  # nanobind needs exceptions, and module BMIs re-emit exception flags into every importer.
  set(myproject_DISABLE_EXCEPTIONS
      OFF
      CACHE BOOL "Disable C++ exceptions (forced OFF: Python bindings need them)" FORCE)
endif()

# Local cmake/ comes first, so a same-named module there overrides ANTfrastructure's (AGENTS.md section 2).
set(KATAGLYPHIS_ANTFRASTRUCTURE_CMAKE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ANTfrastructure/cmake")
# Probe a module with no local copy, so an uninitialised submodule fails here and not deep in ProjectOptions.
if(NOT EXISTS "${KATAGLYPHIS_ANTFRASTRUCTURE_CMAKE_DIR}/CompilerWarnings.cmake")
  message(
    FATAL_ERROR
      "ANTfrastructure submodule not checked out: ${KATAGLYPHIS_ANTFRASTRUCTURE_CMAKE_DIR} has no CMake modules. "
      "Run: git submodule update --init --recursive")
endif()
list(
  APPEND
  CMAKE_MODULE_PATH
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
  "${KATAGLYPHIS_ANTFRASTRUCTURE_CMAKE_DIR}")

include(PreventInSourceBuilds)
include(ProjectOptions)
include(MsvcRuntime)

myproject_setup_options()

myproject_global_options()

option(KATAGLYPHIS_ENABLE_TIME_TRACE "Enable Clang -ftime-trace for build profiling" OFF)
# The arm64 cross lane builds Release only, and its windows-11-arm job is the only place an arm64 test can run.
option(KATAGLYPHIS_RELEASE_TESTS
       "Also build the commit, compile, fuzz and perf suites in Release (the arm64 cross lane)" OFF)
if(KATAGLYPHIS_ENABLE_TIME_TRACE AND CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
  message(STATUS "=== ENABLING CLANG TIME TRACE PROFILING ===")
  message(STATUS "Look for .json trace files next to the compiled objects.")
  if(MSVC)
    add_compile_options("/clang:-ftime-trace")
  else()
    add_compile_options("-ftime-trace")
  endif()
endif()

message(STATUS "About to call the local options function.")
myproject_local_options()

include(SystemLibDependencies)
# Here, not in Src/: its include_guard(GLOBAL) would keep the closure script paths in Src's scope only.
include(CPackCommon)
if(myproject_ENABLE_SANITIZER_ADDRESS)
  if(MSVC)
    add_compile_definitions(
      _DISABLE_VECTOR_ANNOTATION
      _DISABLE_STRING_ANNOTATION
      _DISABLE_OPTIONAL_ANNOTATION
      _ITERATOR_DEBUG_LEVEL=0)
    if(NOT
       CMAKE_CXX_COMPILER_ID
       STREQUAL
       "Clang")
      add_compile_options(/fsanitize=address /Zi)
      add_link_options(/INCREMENTAL:NO)
    endif()
    # clang-cl keeps the CRT as passed in: asan_dynamic supports /MD, and forcing /MT breaks failifmismatch.
  else()
    add_compile_options(-fsanitize=address)
    add_link_options(-fsanitize=address)
  endif()
endif()

if(myproject_ENABLE_COVERAGE
   AND NOT
       CMAKE_BUILD_TYPE
       STREQUAL
       "Release"
   AND CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")

  if(MSVC)
    # lld-link does not understand the profile flags, so pass them via /clang: and link the runtime explicitly.
    add_compile_options(/clang:-fprofile-instr-generate /clang:-fcoverage-mapping)
    execute_process(
      COMMAND ${CMAKE_CXX_COMPILER} --print-resource-dir
      RESULT_VARIABLE _GLOBAL_RESOURCE_DIR_RC
      OUTPUT_VARIABLE _GLOBAL_CLANG_RESOURCE_DIR
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    # A requested coverage build must instrument or fail; a warning let uninstrumented builds through.
    if(NOT
       _GLOBAL_RESOURCE_DIR_RC
       EQUAL
       0
       OR "${_GLOBAL_CLANG_RESOURCE_DIR}" STREQUAL "")
      message(FATAL_ERROR "Coverage was requested, but '${CMAKE_CXX_COMPILER} --print-resource-dir' failed "
                          "(exit ${_GLOBAL_RESOURCE_DIR_RC}); cannot locate the clang profile runtime to link.")
    endif()
    set(_GLOBAL_RUNTIME_DIR "${_GLOBAL_CLANG_RESOURCE_DIR}/lib/windows")
    set(_GLOBAL_PROFILE_LIB "${_GLOBAL_RUNTIME_DIR}/clang_rt.profile-x86_64.lib")
    if(NOT EXISTS "${_GLOBAL_PROFILE_LIB}")
      message(FATAL_ERROR "Coverage was requested, but the clang-cl profile runtime is missing: "
                          "${_GLOBAL_PROFILE_LIB}")
    endif()
    add_link_options("/LIBPATH:${_GLOBAL_RUNTIME_DIR}")
    link_libraries(clang_rt.profile-x86_64)
  else()
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
  endif()

endif()

if(KATAGLYPHIS_BUILD_PYTHON_BINDINGS)
  find_package(Python 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
endif()

option(KATAGLYPHIS_FUZZING_MODE
       "Coverage-guided FuzzTest: its ASan and coverage on every target, the project's sanitizers off" OFF)
if(KATAGLYPHIS_FUZZING_MODE)
  if(myproject_ENABLE_SANITIZER_ADDRESS OR myproject_ENABLE_SANITIZER_UNDEFINED)
    message(FATAL_ERROR "KATAGLYPHIS_FUZZING_MODE brings FuzzTest's own ASan; turn myproject's sanitizers off")
  endif()
  # The macro reads FUZZTEST_FUZZING_MODE, which third_party sets only later.
  set(FUZZTEST_FUZZING_MODE ON)
  include(${CMAKE_CURRENT_SOURCE_DIR}/third_party/FUZZTEST/cmake/FuzzTestFlagSetup.cmake)
  fuzztest_setup_fuzzing_flags()
endif()

add_subdirectory(third_party)

add_subdirectory(Src)

if(KATAGLYPHIS_BUILD_PYTHON_BINDINGS)
  add_subdirectory(Bindings/python)
endif()

if(NOT WINDOWS_CI AND BUILD_TESTING)
  include(CTest)
  enable_testing()
  message(STATUS "WINDOWS_CI is OFF or not defined.")
else()
  message(STATUS "WINDOWS_CI is OFF or not defined.")
endif()

if(BUILD_TESTING)
  message(STATUS "Tests are enabled.!")
  if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_subdirectory(Test/commit)
    add_subdirectory(Test/compile)
    if(NOT myproject_ENABLE_SANITIZER_THREAD)
      add_subdirectory(Test/fuzz)
      message(STATUS "Building test suites: commit, compile, fuzz (Debug)")
      # The real model runs natively on the Linux lanes, which fetch it before ctest; QEMU would take too long.
      if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
        add_subdirectory(Test/golden)
      endif()
    else()
      message(STATUS "Building test suites: commit, compile (Debug, skipped fuzz due to TSAN)")
    endif()
  elseif(CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    add_subdirectory(Test/perf)
    message(STATUS "Building test suite: perf (RelWithDebInfo)")
  elseif(CMAKE_BUILD_TYPE STREQUAL "Release" AND KATAGLYPHIS_RELEASE_TESTS)
    add_subdirectory(Test/commit)
    add_subdirectory(Test/compile)
    add_subdirectory(Test/fuzz)
    add_subdirectory(Test/perf)
    message(STATUS "Building test suites: commit, compile, fuzz, perf (Release, KATAGLYPHIS_RELEASE_TESTS)")
  else()
    message(
      STATUS
        "Skipping test suites for CMAKE_BUILD_TYPE='${CMAKE_BUILD_TYPE}'. Use Debug for commit/compile/fuzz or RelWithDebInfo for perf."
    )
  endif()
else()
  message(STATUS "Tests are disabled.!")
endif()

# for correct library output needed
install(
  TARGETS ${PROJECT_NAME}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(TARGET ${PROJECT_NAME}_cli)
  install(TARGETS ${PROJECT_NAME}_cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
option(KATAGLYPHIS_PACKAGE_DEMO_MODEL "Install the locked demo model and its notices" OFF)
if(PROJECT_IS_TOP_LEVEL
   AND KATAGLYPHIS_PACKAGE_DEMO_MODEL
   AND NOT TARGET ${PROJECT_NAME}_demo)
  message(FATAL_ERROR "Packaging the demo model requires the ONNX Runtime demo target")
endif()
if(TARGET ${PROJECT_NAME}_demo)
  install(TARGETS ${PROJECT_NAME}_demo RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  if(PROJECT_IS_TOP_LEVEL AND KATAGLYPHIS_PACKAGE_DEMO_MODEL)
    target_compile_definitions(${PROJECT_NAME}_demo PRIVATE KATAGLYPHIS_BUNDLED_DEMO_MODEL=1)
    foreach(_dir CMAKE_INSTALL_BINDIR CMAKE_INSTALL_LIBDIR CMAKE_INSTALL_DATAROOTDIR)
      if(NOT
         "${${_dir}}"
         MATCHES
         "^[A-Za-z0-9_+.-]+(/[A-Za-z0-9_+.-]+)*$"
         OR "${${_dir}}" MATCHES "(^|/)\\.\\.?(/|$)")
        message(FATAL_ERROR "${_dir} must be a relocatable relative install directory: ${${_dir}}")
      endif()
    endforeach()
    if(WIN32)
      set(DEMO_MODEL_INSTALL_DIR "${CMAKE_INSTALL_BINDIR}/models")
    else()
      set(DEMO_MODEL_INSTALL_DIR "${CMAKE_INSTALL_DATAROOTDIR}/accelerantgine/models")
      file(
        RELATIVE_PATH
        _demo_model_from_private
        "/${CMAKE_INSTALL_LIBDIR}/accelerantgine"
        "/${DEMO_MODEL_INSTALL_DIR}")
      file(
        RELATIVE_PATH
        _demo_model_from_bin
        "/${CMAKE_INSTALL_BINDIR}"
        "/${DEMO_MODEL_INSTALL_DIR}")
      target_compile_definitions(
        ${PROJECT_NAME}_demo PRIVATE "KATAGLYPHIS_DEMO_MODEL_DIR_FROM_PRIVATE=\"${_demo_model_from_private}\""
                                     "KATAGLYPHIS_DEMO_MODEL_DIR_FROM_BIN=\"${_demo_model_from_bin}\"")
    endif()
    configure_file(cmake/InstallDemoModel.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/InstallDemoModel.cmake" @ONLY)
    install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/InstallDemoModel.cmake")
  endif()
endif()

if(UNIX AND NOT APPLE)
  install(
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/resources/packaging/${PROJECT_NAME}.desktop
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications
    RENAME ${PROJECT_APP_ID}.desktop)
  install(
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/resources/packaging/${PROJECT_NAME}.appdata.xml
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/metainfo
    RENAME ${PROJECT_APP_ID}.appdata.xml)
  install(
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/images/Engine_logo.png
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps
    RENAME ${PROJECT_APP_ID}.png)
  # The source logo too, so desktops that scale icons never upscale the 256 px rendering.
  install(
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/images/logo.svg
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
    RENAME ${PROJECT_APP_ID}.svg)
endif()

# This tree only: embedded in a Flutter runner, CMAKE_SOURCE_DIR is the runner's, whose targets are not ours.
kataglyphis_check_msvc_runtime("${CMAKE_CURRENT_SOURCE_DIR}")

include(CPackOptions)
