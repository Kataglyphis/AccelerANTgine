# The Rust bridge's crate graph for the target Corrosion builds: a forbidden crate or one over the budget fails the build.
include(CargoLicenseStager)

set(_accelerantgine_oxidant "${PROJECT_SOURCE_DIR}/third_party/OxidANT")
set(_accelerantgine_cargo_licenses "${PROJECT_BINARY_DIR}/cargo-licenses")
# The graph's own size per platform; Windows adds the console and system crates. Raise one only when reviewed.
set(_accelerantgine_cargo_budget 80)
if(WIN32)
  set(_accelerantgine_cargo_budget 87)
endif()
# No GPU, window, GUI, async or media crate, and nothing that stands in for the chain's ONNX Runtime: `ort` only loads that.
kataglyphis_cargo_license_command(
  _accelerantgine_cargo_stager
  WORKSPACE
  "${_accelerantgine_oxidant}"
  ROOT_PACKAGE
  kataglyphis_accel_bridge
  TARGET
  "${Rust_CARGO_TARGET_CACHED}"
  POLICY
  "${_accelerantgine_oxidant}/packaging/cargo-license-policy.json"
  OUTPUT_DIR
  "${_accelerantgine_cargo_licenses}"
  FORBID
  "wgpu*"
  "naga*"
  "winit*"
  "egui*"
  "tokio*"
  "gstreamer*"
  "ort-candle*"
  "ort-tract*"
  "ort-web*"
  "tract*"
  MAX_RUNTIME_PACKAGES
  ${_accelerantgine_cargo_budget}
)
add_custom_command(
  OUTPUT "${_accelerantgine_cargo_licenses}/manifest.json"
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_accelerantgine_cargo_licenses}"
  # Every platform's crates: this may run before Corrosion's build, and the install's notices read them offline.
  COMMAND "${Rust_CARGO_CACHED}" fetch --locked --manifest-path "${_accelerantgine_oxidant}/Cargo.toml"
  COMMAND ${_accelerantgine_cargo_stager}
  DEPENDS "${_accelerantgine_oxidant}/Cargo.lock" "${_accelerantgine_oxidant}/packaging/cargo-license-policy.json"
  VERBATIM
)
add_custom_target(accelerantgine_cargo_licenses ALL DEPENDS "${_accelerantgine_cargo_licenses}/manifest.json")
