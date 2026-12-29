#pragma once

// The ONNX Runtime this library links, named to OxidANT: its session and its text engine then use the same one.

#include "install_paths.hpp"
#include "oxidant_bridge/session.h"
#include "utf8_path.hpp"

#include <onnxruntime_c_api.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

namespace kataglyphis {

// Before every bridged call that may load ONNX Runtime; only the first one names it.
inline void name_linked_runtime()
{
    static const bool named = [] {
        // An address in the library's own data: a program may stand in for the address of its function.
        const auto loaded = antfrastructure::install_paths::module_path(OrtGetApiBase());
        // Through links such as /opt/opencv5/lib: a plugin module lies beside the real file.
        std::error_code unresolved;
        const auto file = std::filesystem::canonical(loaded.value_or(std::filesystem::path{}), unresolved);
        const std::string path = unresolved ? std::string{} : antfrastructure::utf8_paths::utf8_text(file);
        return !path.empty()
               && kataglyphis::oxidant::accel::session::host_links(
                 { reinterpret_cast<const std::uint8_t *>(path.data()), path.size() });
    }();
    static_cast<void>(named);
}

}// namespace kataglyphis
