include_guard(GLOBAL)

# By path: the GPU preflight and the suites run this file without the project's module path.
include("${CMAKE_CURRENT_LIST_DIR}/../third_party/ANTfrastructure/cmake/ChainOnnxRuntime.cmake")

# GenAI's header dir under root, and the chain proof ORT has for the library text_generation.cpp loads at run time.
function(accelerantgine_find_chain_genai root out_include_dir)
  unset(_genai_include CACHE)
  find_path(
    _genai_include
    NAMES ort_genai_c.h
    PATHS "${root}/include" "${root}"
    NO_DEFAULT_PATH NO_CACHE)
  if(NOT _genai_include)
    message(
      FATAL_ERROR
        "ONNX Runtime GenAI: no ort_genai_c.h under ${root}. Only the family image's chain build is allowed; nothing else is searched."
    )
  endif()
  set(_genai_runtime "${root}/lib/libonnxruntime-genai.so")
  if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(_genai_runtime "${root}/bin/onnxruntime-genai.dll")
    if(NOT EXISTS "${_genai_runtime}")
      set(_genai_runtime "${root}/lib/onnxruntime-genai.dll")
    endif()
  endif()
  kataglyphis_assert_chain_genai("${_genai_runtime}")
  set(${out_include_dir}
      "${_genai_include}"
      PARENT_SCOPE)
endfunction()

function(
  accelerantgine_demo_default_device
  variant
  system_name
  out)
  if(variant STREQUAL "cpu")
    set(_device cpu)
  elseif(variant STREQUAL "nvidia")
    set(_device cuda)
  elseif(variant STREQUAL "amd" AND system_name STREQUAL "Linux")
    set(_device migraphx)
  elseif(variant STREQUAL "amd" AND system_name STREQUAL "Windows")
    set(_device directml)
  else()
    message(FATAL_ERROR "No demo device for ${variant} on ${system_name}")
  endif()
  set(${out}
      "${_device}"
      PARENT_SCOPE)
endfunction()

function(
  accelerantgine_configure_demo_device
  target
  variant
  system_name)
  accelerantgine_demo_default_device("${variant}" "${system_name}" _device)
  target_compile_definitions(${target} PRIVATE "KATAGLYPHIS_DEMO_DEFAULT_DEVICE=\"${_device}\"")
endfunction()

function(
  accelerantgine_find_windows_ort_file
  root
  name
  out)
  set(_selected "")
  foreach(_directory lib bin)
    if(EXISTS "${root}/${_directory}/${name}" AND NOT IS_DIRECTORY "${root}/${_directory}/${name}")
      set(_selected "${root}/${_directory}/${name}")
    endif()
  endforeach()
  set(${out}
      "${_selected}"
      PARENT_SCOPE)
endfunction()

function(
  accelerantgine_validate_ort_package_variant
  variant
  system_name
  system_processor
  top_level)
  if(NOT
     variant
     MATCHES
     "^(cpu|nvidia|amd)$")
    message(FATAL_ERROR "KATAGLYPHIS_ORT_VARIANT must be cpu, nvidia or amd")
  endif()
  if(variant STREQUAL "cpu")
    return()
  endif()
  if(NOT top_level)
    message(FATAL_ERROR "GPU package variants require a top-level build")
  endif()
  string(TOLOWER "${system_processor}" _gpu_arch)
  if(system_name STREQUAL "Windows")
    if(NOT
       _gpu_arch
       MATCHES
       "^(x86_64|amd64|x64)$")
      message(FATAL_ERROR "Windows GPU packages require x64")
    endif()
    return()
  endif()
  if(NOT
     system_name
     STREQUAL
     "Linux")
    message(FATAL_ERROR "GPU package variants require Linux or Windows")
  endif()
  if(NOT
     _gpu_arch
     MATCHES
     "^(x86_64|amd64|x64|aarch64|arm64)$")
    message(FATAL_ERROR "GPU package variants do not support Linux ${system_processor}")
  endif()
  if(variant STREQUAL "amd" AND _gpu_arch MATCHES "^(aarch64|arm64)$")
    message(FATAL_ERROR "Linux arm64 ROCm packages are not supported by this build matrix")
  endif()
endfunction()

# Asks the hub whether it has what .github/gpu-packages.json names; CI asks the same before it pulls an image.
function(accelerantgine_require_gpu_packaging_hub source_dir out_helper)
  set(_hub "${source_dir}/third_party/ANTfrastructure")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env --unset=GITHUB_OUTPUT python3 -I "${_hub}/shared/python/gpu_packages.py" matrix
            all --platform linux --root "${source_dir}"
    RESULT_VARIABLE _status
    OUTPUT_QUIET
    ERROR_VARIABLE _why)
  if(NOT
     _status
     STREQUAL
     "0")
    # Indented, so that CMake does not wrap it.
    message(FATAL_ERROR "GPU packaging needs another pin of ANTfrastructure:\n  ${_why}")
  endif()
  set(${out_helper}
      "${_hub}/linux/scripts/06-packaging/ort-runtime-bundle.sh"
      PARENT_SCOPE)
endfunction()

function(
  accelerantgine_gpu_host_dependencies
  helper
  provider
  kind
  out_sonames)
  execute_process(
    COMMAND bash -c [=[set -e; source "$1"; ort_host_runtime_needed "$2" "$3"]=] _ "${helper}" "${provider}" "${kind}"
    RESULT_VARIABLE _status
    OUTPUT_VARIABLE _needed
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT
     _status
     STREQUAL
     "0"
     OR _needed STREQUAL "")
    message(FATAL_ERROR "Cannot identify ${kind} provider host-runtime dependencies")
  endif()
  string(
    REPLACE "\n"
            ";"
            _sonames
            "${_needed}")
  foreach(_soname IN LISTS _sonames)
    if(NOT
       _soname
       MATCHES
       "^[A-Za-z0-9._+-]+$")
      message(FATAL_ERROR "Invalid host-runtime dependency: ${_soname}")
    endif()
  endforeach()
  set(${out_sonames}
      "${_sonames}"
      PARENT_SCOPE)
endfunction()

# The staged module must still be the image's bytes after the closure ran over the tree.
function(accelerantgine_install_plugin_module_proof helper module)
  install(
    CODE "set(_pkg \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
execute_process(COMMAND bash -c [=[set -e; source \"$1\"; ort_assert_plugin_module \"$2\"]=] _ \"${helper}\" \"\${_pkg}/${module}\" COMMAND_ERROR_IS_FATAL ANY)"
  )
endfunction()

function(accelerantgine_install_gpu_host_runtime_guard helper kind)
  install(
    CODE "set(_pkg \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
execute_process(COMMAND bash -c [=[set -e; source \"$1\"; ort_assert_no_bundled_host_runtime \"$2\" \"$3\"]=] _ \"${helper}\" \"\${_pkg}\" \"${kind}\" COMMAND_ERROR_IS_FATAL ANY)"
  )
endfunction()
