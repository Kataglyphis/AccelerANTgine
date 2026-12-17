# The browser build: the detector's preprocessing and decoding as one WebAssembly module; docs/source/webassembly.rst says why.
include(EmbedTextFile)

set(_src "${PROJECT_SOURCE_DIR}/Src")
configure_file("${_src}/KataglyphisCppProjectConfig.ixx.in"
               "${CMAKE_CURRENT_BINARY_DIR}/KataglyphisCppProjectConfig.ixx" @ONLY)

add_executable(accelerantgine_web)
target_sources(
  accelerantgine_web
  PRIVATE detector_web.cpp ort_threads_web.cpp "${_src}/yolo_math.cpp"
  PRIVATE FILE_SET
          CXX_MODULES
          BASE_DIRS
          "${_src}"
          "${CMAKE_CURRENT_BINARY_DIR}"
          FILES
          "${_src}/config_error.ixx"
          "${_src}/execution_provider.ixx"
          "${_src}/gstreamer_pipeline.ixx"
          "${_src}/log.ixx"
          "${_src}/onnx_inference_engine.ixx"
          "${_src}/toml_config.ixx"
          "${_src}/yolo_detector.ixx"
          "${CMAKE_CURRENT_BINARY_DIR}/KataglyphisCppProjectConfig.ixx")
kataglyphis_embed_text_file(accelerantgine_web "${PROJECT_SOURCE_DIR}/resources/coco-classes.txt" kCocoClassList)
target_include_directories(accelerantgine_web PRIVATE "${_src}")
target_compile_features(accelerantgine_web PRIVATE cxx_std_23)
target_compile_options(
  accelerantgine_web
  PRIVATE -fno-exceptions
          -msimd128
          -Wall
          -Wextra
          -Werror)
target_link_options(
  accelerantgine_web
  PRIVATE
  -fno-exceptions
  -lembind
  -sMODULARIZE=1
  -sEXPORT_ES6=1
  -sEXPORT_NAME=createAccelerantgine
  -sENVIRONMENT=web,worker,node
  -sALLOW_MEMORY_GROWTH=1
  -sFILESYSTEM=0)

set(_site "${CMAKE_BINARY_DIR}/site")
set_target_properties(
  accelerantgine_web
  PROPERTIES OUTPUT_NAME accelerantgine
             SUFFIX .mjs
             CXX_SCAN_FOR_MODULES ON
             RUNTIME_OUTPUT_DIRECTORY "${_site}")
foreach(_page index.html app.mjs detector.mjs)
  configure_file("${_page}" "${_site}/${_page}" COPYONLY)
endforeach()
