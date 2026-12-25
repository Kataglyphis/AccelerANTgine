# Python bindings (nanobind); nanobind and find_package(Python) are set up in third_party/CMakeLists.txt.

option(KATAGLYPHIS_PYTHON_STUBS "Generate .pyi stubs for the Python bindings" ON)

# FREE_THREADED takes effect only against a free-threaded Python (3.14t); a GIL build is unchanged.
nanobind_add_module(
  kataglyphis_python
  NB_STATIC
  FREE_THREADED
  kataglyphis_bindings.cpp)

set_target_properties(
  kataglyphis_python
  PROPERTIES OUTPUT_NAME "_core"
             # The TU imports the project's modules, and the global scan switch is OFF for clang-cl.
             CXX_SCAN_FOR_MODULES ON
             # On ELF the extension must find the core shared library next to it in the package.
             BUILD_RPATH "$ORIGIN"
             INSTALL_RPATH "$ORIGIN")

target_compile_features(kataglyphis_python PRIVATE cxx_std_23)

# No myproject_warnings: nanobind's headers are not warning-clean; the BMI-relevant options still arrive via PUBLIC.
target_link_libraries(kataglyphis_python PRIVATE AccelerANTgine)

# --- Stage an importable package into <build>/python/kataglyphis_inference ---
set(KATAGLYPHIS_PY_STAGE_DIR "${CMAKE_BINARY_DIR}/python/kataglyphis_inference")

add_custom_command(
  TARGET kataglyphis_python
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${KATAGLYPHIS_PY_STAGE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:kataglyphis_python>" "${KATAGLYPHIS_PY_STAGE_DIR}/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/kataglyphis_inference/__init__.py"
          "${KATAGLYPHIS_PY_STAGE_DIR}/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:AccelerANTgine>" "${KATAGLYPHIS_PY_STAGE_DIR}/"
  COMMENT "Staging Python package into ${KATAGLYPHIS_PY_STAGE_DIR}")

# --- Type stubs (.pyi) -------------------------------------------------------
if(KATAGLYPHIS_PYTHON_STUBS)
  nanobind_add_stub(
    kataglyphis_python_stub
    MODULE
    kataglyphis_inference._core
    OUTPUT
    "${KATAGLYPHIS_PY_STAGE_DIR}/_core.pyi"
    PYTHON_PATH
    "${CMAKE_BINARY_DIR}/python"
    MARKER_FILE
    "${KATAGLYPHIS_PY_STAGE_DIR}/py.typed"
    PATTERN_FILE
    "${CMAKE_CURRENT_SOURCE_DIR}/stubgen-patterns.txt"
    DEPENDS
    kataglyphis_python)
endif()

# --- Wheel install rules (scikit-build-core installs only the python_bindings component) ---
install(
  TARGETS kataglyphis_python
  LIBRARY DESTINATION kataglyphis_inference COMPONENT python_bindings
  RUNTIME DESTINATION kataglyphis_inference COMPONENT python_bindings)
install(
  FILES kataglyphis_inference/__init__.py
  DESTINATION kataglyphis_inference
  COMPONENT python_bindings)
install(
  TARGETS AccelerANTgine
  RUNTIME DESTINATION kataglyphis_inference COMPONENT python_bindings
  LIBRARY DESTINATION kataglyphis_inference COMPONENT python_bindings
  ARCHIVE DESTINATION lib COMPONENT python_native_dev)
if(KATAGLYPHIS_PYTHON_STUBS)
  install(
    FILES "${KATAGLYPHIS_PY_STAGE_DIR}/_core.pyi" "${KATAGLYPHIS_PY_STAGE_DIR}/py.typed"
    DESTINATION kataglyphis_inference
    COMPONENT python_bindings)
endif()
include(ThirdPartyNotices)
accelerantgine_check_linked_notices(wheel AccelerANTgine kataglyphis_python)
accelerantgine_install_wheel_notices(python_bindings)

# --- CTest hook (only active in configurations that enable testing) ----------
if(BUILD_TESTING)
  execute_process(
    COMMAND "${Python_EXECUTABLE}" -c "import pytest"
    RESULT_VARIABLE _pytest_missing
    OUTPUT_QUIET ERROR_QUIET)
  if(_pytest_missing EQUAL 0)
    add_test(NAME python_bindings COMMAND "${Python_EXECUTABLE}" -m pytest "${CMAKE_SOURCE_DIR}/Test/python" -v)
    set_tests_properties(python_bindings PROPERTIES ENVIRONMENT "PYTHONPATH=${CMAKE_BINARY_DIR}/python")
  else()
    message(STATUS "pytest not available in ${Python_EXECUTABLE} — skipping python_bindings ctest registration")
  endif()
endif()
