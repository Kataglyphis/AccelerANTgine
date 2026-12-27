# What the Rust bridge needs from OxidANT's workspace manifest, checked before Corrosion imports it.
include_guard(GLOBAL)

# Stops unless the manifest's bridge profile unwinds: under panic = "abort" a Rust panic ends the host process.
function(accelerantgine_check_bridge_profile manifest)
  if(NOT EXISTS "${manifest}")
    message(
      FATAL_ERROR
      "Run: git submodule update --init third_party/OxidANT\nIt is not checked out: ${manifest} is missing."
    )
  endif()
  file(READ "${manifest}" _text)
  # A leading newline lets the first table match; the profile ends where the next table starts.
  string(REGEX MATCH "\n\\[profile\\.bridge\\][ \t]*\r?\n[^[]*" _profile "\n${_text}")
  foreach(_setting [[inherits = "release"]] [[panic = "unwind"]])
    string(FIND "${_profile}" "\n${_setting}" _at)
    if(_at EQUAL -1)
      message(FATAL_ERROR "[profile.bridge] must say ${_setting}, or a Rust panic ends the host process:\n${manifest}")
    endif()
  endforeach()
endfunction()
