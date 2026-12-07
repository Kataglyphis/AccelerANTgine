#pragma once

// Standalone programs isolate packaged plugins; library embedders retain their environment.
#if defined(_WIN32)
#include "install_paths.hpp"

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace kataglyphis::standalone_gstreamer {

inline auto isolate_packaged_plugins() -> bool
{
    const auto directory = antfrastructure::install_paths::executable_directory();
    if (!directory.has_value()) { return false; }
    const auto &bin = *directory;
    bool packaged = false;
    for (const auto &candidate : { bin / "gstreamer-1.0", bin / "lib/gstreamer-1.0", bin / "../lib/gstreamer-1.0" }) {
        std::error_code error;
        if (std::filesystem::is_directory(candidate, error) && !error) {
            packaged = true;
            break;
        }
    }
    if (!packaged) { return true; }
    for (const wchar_t *name : { L"GST_PLUGIN_PATH",
           L"GST_PLUGIN_PATH_1_0",
           L"GST_PLUGIN_SYSTEM_PATH",
           L"GST_PLUGIN_SYSTEM_PATH_1_0",
           L"GST_PLUGIN_SCANNER",
           L"GST_PLUGIN_SCANNER_1_0",
           L"GST_REGISTRY",
           L"GST_REGISTRY_1_0",
           L"GST_REGISTRY_FORK" }) {
        if (_wputenv_s(name, L"") != 0) { return false; }
    }
    return true;
}

}// namespace kataglyphis::standalone_gstreamer
#endif
