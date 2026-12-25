# Only this project's identity; the CPack wiring is ANTfrastructure's CPackCommon.
include(CPackCommon)
include(ThirdPartyNotices)
include(ChainOnnxRuntime)
include(OrtPackageVariant)

kataglyphis_cpack_common(
  VENDOR
  "${AUTHOR}"
  PACKAGE_ICON
  "${CMAKE_CURRENT_SOURCE_DIR}/images/Engine_logo.png"
  # EGL and the X extension libraries remain host-owned and are used by the media closure.
  DEBIAN_DEPENDS
  "libc6 (>= 2.31), libegl1, libxext6, libxrender1"
  NSIS_WELCOME_TITLE
  "Inference on caffeine boost."
  NSIS_FINISH_TITLE
  "AccelerANTgine is installed."
  NSIS_HEADER_IMAGE
  "${CMAKE_CURRENT_SOURCE_DIR}/images/Engine_logo.bmp"
  NSIS_MUI_ICON
  "${CMAKE_CURRENT_SOURCE_DIR}/images/faviconNew.ico"
  # Never change it or share it: the upgrade code is the MSI identity, and a shared one lets products uninstall each other.
  WIX_UPGRADE_GUID
  "38C420D3-727D-475C-97E4-7406AA16E1F1"
  WIX_PRODUCT_ICON
  "${CMAKE_CURRENT_SOURCE_DIR}/images/faviconNew.ico"
  WIX_DEFAULT
  OFF
  APPIMAGE_DEFAULT
  ON
  # Must match the install() RENAMEs in CMakeLists.txt: the AppImage generator resolves both by name.
  APPIMAGE_DESKTOP_FILE
  "${PROJECT_APP_ID}.desktop"
  APPIMAGE_ICON_NAME
  "${PROJECT_APP_ID}.png"
  # Under /usr the .desktop file and icon land where a desktop looks for them.
  UNIX_INSTALL_PREFIX
  "/usr"
  # NSIS resolves against MAX_PATH, which the full descriptive name overruns in deep workspaces.
  SHORT_WINDOWS_FILE_NAME)

if(WIN32
   AND PROJECT_IS_TOP_LEVEL
   AND NOT
       KATAGLYPHIS_ORT_VARIANT
       STREQUAL
       "cpu")
  # The GPU lane proves finished ZIP and MSI bytes; do not ship an unverified NSIS payload.
  set(CPACK_GENERATOR "ZIP;WIX")
  string(APPEND CPACK_PACKAGE_FILE_NAME "-gpu-${KATAGLYPHIS_ORT_VARIANT}")
endif()

if(WIN32
   AND PROJECT_IS_TOP_LEVEL
   AND KATAGLYPHIS_GST_PLUGIN_DIR)
  install(DIRECTORY "${KATAGLYPHIS_GST_PLUGIN_DIR}/" DESTINATION "${CMAKE_INSTALL_LIBDIR}/gstreamer-1.0")
  if(NOT EXISTS "${KATAGLYPHIS_GST_PLUGIN_SCANNER}")
    message(FATAL_ERROR "KATAGLYPHIS_GST_PLUGIN_SCANNER names no scanner: '${KATAGLYPHIS_GST_PLUGIN_SCANNER}'")
  endif()
  install(PROGRAMS "${KATAGLYPHIS_GST_PLUGIN_SCANNER}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

# The image's own GStreamer and plugins travel, never the distro's; an embedding project bundles its own (AGENTS.md).
if(UNIX
   AND NOT APPLE
   AND PROJECT_IS_TOP_LEVEL)
  find_package(PkgConfig REQUIRED)
  pkg_get_variable(_gst_plugins_dir gstreamer-1.0 pluginsdir)
  pkg_get_variable(_gst_lib_dir gstreamer-1.0 libdir)
  pkg_get_variable(_ffmpeg_lib_dir libavcodec libdir)
  set(_gst_plugin_dest "${CMAKE_INSTALL_LIBDIR}/accelerantgine/gstreamer-1.0")
  set(_gst_plugins
      coreelements
      app
      videoconvertscale
      videorate
      videofilter
      videotestsrc
      jpeg
      playback
      typefindfunctions
      rawparse
      videoparsersbad
      debugutilsbad
      video4linux2
      libav
      isomp4
      rswebrtc
      rsrtp
      webrtc
      nice
      dtls
      srtp
      sctp
      rtpmanager
      rtp
      vpx)
  foreach(_plugin IN LISTS _gst_plugins)
    set(_file "${_gst_plugins_dir}/libgst${_plugin}.so")
    if(NOT EXISTS "${_file}")
      message(FATAL_ERROR "GStreamer plugin ${_plugin} is not in ${_gst_plugins_dir}")
    endif()
    file(REAL_PATH "${_file}" _real)
    install(
      FILES "${_real}"
      DESTINATION "${_gst_plugin_dest}"
      RENAME "libgst${_plugin}.so")
  endforeach()
  # H.264 is a second codec offer and libcamerasrc serves Pi cameras; both are optional extras.
  foreach(_file "${_gst_plugins_dir}/libgstopenh264.so" "/opt/libcamera/lib/gstreamer-1.0/libgstlibcamera.so")
    if(EXISTS "${_file}")
      file(REAL_PATH "${_file}" _real)
      get_filename_component(_name "${_file}" NAME)
      install(
        FILES "${_real}"
        DESTINATION "${_gst_plugin_dest}"
        RENAME "${_name}")
    endif()
  endforeach()
  # bundle-loader.sh below leaves a launcher here, so the scanner runs under the same glibc as the executables.
  pkg_get_variable(_gst_scanner_dir gstreamer-1.0 pluginscannerdir)
  set(_gst_scanner_launcher "${CMAKE_INSTALL_LIBDIR}/accelerantgine/libexec/gst-plugin-scanner")
  if(NOT EXISTS "${_gst_scanner_dir}/gst-plugin-scanner")
    message(FATAL_ERROR "gst-plugin-scanner is not in '${_gst_scanner_dir}'")
  endif()
  file(REAL_PATH "${_gst_scanner_dir}/gst-plugin-scanner" _real)
  install(
    PROGRAMS "${_real}"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/accelerantgine/libexec"
    RENAME gst-plugin-scanner)
  # libsrtp2's NSS dlopens its softokn and freebl modules from beside libnss3, which the closure bundles.
  find_library(_nss3 nss3)
  if(_nss3)
    get_filename_component(_nss_dir "${_nss3}" DIRECTORY)
    foreach(_module libsoftokn3.so libfreeblpriv3.so libfreebl3.so)
      if(EXISTS "${_nss_dir}/${_module}")
        file(REAL_PATH "${_nss_dir}/${_module}" _real)
        install(
          FILES "${_real}"
          DESTINATION "${CMAKE_INSTALL_LIBDIR}/accelerantgine"
          RENAME "${_module}")
      endif()
    endforeach()
  endif()
endif()

# The compiler's libstdc++, the chain ORT and the image's glibc: GCC 16.2's and glibc 2.43 are newer than Debian 13's.
get_filename_component(_ort_lib_dir "${_ONNXRUNTIME_LIB}" DIRECTORY)
set(_gpu_closure_args "")
set(_gpu_kind "")
set(_gpu_protect "")
if(PROJECT_IS_TOP_LEVEL
   AND CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND NOT
       KATAGLYPHIS_ORT_VARIANT
       STREQUAL
       "cpu")
  accelerantgine_require_gpu_packaging_hub("${CMAKE_CURRENT_SOURCE_DIR}/third_party/ANTfrastructure" _gpu_helper)
  if(KATAGLYPHIS_ORT_VARIANT STREQUAL "nvidia")
    set(_gpu_kind cuda)
    set(_gpu_module "${_ort_lib_dir}/libonnxruntime_providers_cuda.so")
    foreach(_required "${_ort_lib_dir}/libonnxruntime_providers_shared.so" "${_gpu_module}")
      if(NOT EXISTS "${_required}")
        message(FATAL_ERROR "nvidia package requires ${_required}")
      endif()
    endforeach()
  else()
    set(_gpu_kind migraphx)
    kataglyphis_amdgpu_ep_module(_gpu_module)
    get_filename_component(_gpu_module_name "${_gpu_module}" NAME)
    # The module is proved byte for byte against the image's, so no step may patch it.
    set(_gpu_protect "lib/accelerantgine/${_gpu_module_name}")
    get_filename_component(_amdgpu_ep_root "${_gpu_module}" DIRECTORY)
    get_filename_component(_amdgpu_ep_root "${_amdgpu_ep_root}" DIRECTORY)
    accelerantgine_add_notice_text_root(amdgpu-ep "${_amdgpu_ep_root}")
  endif()
  accelerantgine_gpu_host_dependencies(
    "${_gpu_helper}"
    "${_gpu_module}"
    "${_gpu_kind}"
    _gpu_system)
  install(
    CODE "execute_process(COMMAND bash \"${_gpu_helper}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/accelerantgine\" \"${_ort_lib_dir}\" \"${KATAGLYPHIS_ORT_VARIANT}\" COMMAND_ERROR_IS_FATAL ANY)"
  )
  set(_gpu_closure_args
      EXTERNAL_LIBRARY_PATH
      NO_DEFAULT_SYSTEM
      PRESERVE_ORT_IN_APPIMAGE
      SYSTEM
      ${_gpu_system}
      "libc.so.6"
      "libm.so.6"
      "libpthread.so.0"
      "libdl.so.2"
      "librt.so.1"
      "libresolv.so.2"
      "libutil.so.1"
      "libanl.so.1"
      "libnsl.so.1"
      "ld-linux*.so*"
      "libGL.so.1"
      "libEGL.so.1"
      "libGLX.so.0"
      "libOpenGL.so.0"
      "libX11.so.6"
      "libXext.so.6"
      "libXrender.so.1"
      "libICE.so.6"
      "libSM.so.6")
  string(APPEND CPACK_PACKAGE_FILE_NAME "-gpu-${KATAGLYPHIS_ORT_VARIANT}")
endif()
set(_closure_search
    "${_ort_lib_dir}"
    "${_gst_lib_dir}"
    "${_ffmpeg_lib_dir}"
    "/opt/libcamera/lib"
    "/opt/openvino/runtime/lib/intel64"
    "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}"
    "/lib/${CMAKE_LIBRARY_ARCHITECTURE}")
if(_gst_scanner_launcher)
  set(_scanner_loader_flag "")
  if(_gpu_kind)
    set(_scanner_loader_flag "--external-library-path")
  endif()
  install(
    CODE "execute_process(COMMAND bash \"${CMAKE_CURRENT_SOURCE_DIR}/third_party/ANTfrastructure/linux/scripts/06-packaging/bundle-loader.sh\" ${_scanner_loader_flag} \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/accelerantgine\" \"${_gst_scanner_launcher}\" COMMAND_ERROR_IS_FATAL ANY)"
  )
endif()
kataglyphis_install_linux_closure(
  LOADER
  PRIVATE_DIR
  accelerantgine
  TARGETS
  ${PROJECT_NAME}
  ${PROJECT_NAME}_cli
  ${PROJECT_NAME}_demo
  SEARCH
  ${_closure_search}
  ${_gpu_closure_args}
  PROTECT
  "lib/accelerantgine/libonnxruntime*"
  ${_gpu_protect})
if(PROJECT_IS_TOP_LEVEL AND _gpu_kind STREQUAL "migraphx")
  accelerantgine_install_plugin_module_proof("${_gpu_helper}"
                                             "${CMAKE_INSTALL_LIBDIR}/accelerantgine/${_gpu_module_name}")
endif()
if(PROJECT_IS_TOP_LEVEL AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(_gst_launchers "")
  if(TARGET ${PROJECT_NAME}_cli)
    string(APPEND _gst_launchers " \"$<TARGET_FILE_NAME:${PROJECT_NAME}_cli>\"")
  endif()
  if(TARGET ${PROJECT_NAME}_demo)
    string(APPEND _gst_launchers " \"$<TARGET_FILE_NAME:${PROJECT_NAME}_demo>\"")
  endif()
  if(_gst_launchers)
    install(
      CODE "execute_process(COMMAND bash \"${CMAKE_CURRENT_SOURCE_DIR}/scripts/linux/isolate-package-gstreamer.sh\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\"${_gst_launchers} COMMAND_ERROR_IS_FATAL ANY)"
    )
  endif()
endif()
if(PROJECT_IS_TOP_LEVEL AND _gpu_kind)
  accelerantgine_install_gpu_host_runtime_guard("${_gpu_helper}" "${_gpu_kind}")
endif()
if(PROJECT_IS_TOP_LEVEL AND _gpu_kind)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  if(DEFINED ENV{ORT_CHAIN_WHEEL_DIR})
    set(_gpu_wheels "$ENV{ORT_CHAIN_WHEEL_DIR}")
  else()
    set(_gpu_wheels "/opt/onnxruntime-wheels")
  endif()
  if(CMAKE_STRIP)
    set(_gpu_strip "${CMAKE_STRIP}")
  else()
    set(_gpu_strip strip)
  endif()
  # The CUDA provider is dlopened, so its notices are verified against the same wheel as the staged core.
  if(_gpu_kind STREQUAL "cuda")
    install(
      CODE "set(_pkg \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
execute_process(COMMAND \"${Python3_EXECUTABLE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/third_party/ANTfrastructure/linux/scripts/06-packaging/stage-ort-wheel-licenses.py\" --wheel-dir \"${_gpu_wheels}\" --destination \"\${_pkg}/share\" --strip \"${_gpu_strip}\" --library \"\${_pkg}/${CMAKE_INSTALL_LIBDIR}/accelerantgine/libonnxruntime.so.1\" --library \"\${_pkg}/${CMAKE_INSTALL_LIBDIR}/accelerantgine/libonnxruntime_providers_shared.so\" --library \"\${_pkg}/${CMAKE_INSTALL_LIBDIR}/accelerantgine/libonnxruntime_providers_cuda.so\" COMMAND_ERROR_IS_FATAL ANY)"
    )
  endif()
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyGpuAppImage.cmake.in"
                 "${PROJECT_BINARY_DIR}/VerifyGpuAppImage.cmake" @ONLY)
  list(APPEND CPACK_POST_BUILD_SCRIPTS "${PROJECT_BINARY_DIR}/VerifyGpuAppImage.cmake")
endif()
# The amd64 image links its FFmpeg against OpenVINO, which brings its texts along.
if(EXISTS "/opt/openvino/licenses/LICENSE")
  accelerantgine_add_notice_text_root(openvino "/opt/openvino")
endif()
accelerantgine_check_linked_notices(
  native
  ${PROJECT_NAME}
  ${PROJECT_NAME}_cli
  ${PROJECT_NAME}_demo)
# After the closure: the notices list exactly what each generator is about to pack, in the closure's search order.
accelerantgine_install_linux_notices(SEARCH ${_closure_search})
accelerantgine_install_windows_notices()

include(CPack)
