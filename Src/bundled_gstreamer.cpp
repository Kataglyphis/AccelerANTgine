// A package carries the image's own GStreamer and plugins; see AGENTS.md.
#if defined(__linux__) || defined(_WIN32)
#include "bundled_gstreamer.hpp"
#include "install_paths.hpp"
#include "utf8_path.hpp"

#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <system_error>

namespace kataglyphis::bundled_gstreamer {
namespace {
    const char anchor = 0;

    auto library_dir() -> std::optional<std::filesystem::path>
    { return antfrastructure::install_paths::module_directory(&anchor); }
}// namespace

auto plugin_dir() -> std::string
{
    const auto library = library_dir();
    if (!library.has_value()) { return {}; }
#if defined(_WIN32)
    const auto places = { "gstreamer-1.0", "lib/gstreamer-1.0", "../lib/gstreamer-1.0" };
#else
    // Beside the library when another package embeds it, under CPackOptions.cmake's PRIVATE_DIR in its own.
    const auto places = { "gstreamer-1.0", "accelerantgine/gstreamer-1.0" };
#endif
    for (const char *place : places) {
        std::error_code error;
        const auto dir = std::filesystem::canonical(*library / place, error);
        if (error || !std::filesystem::is_directory(dir, error) || error) { continue; }
        return antfrastructure::utf8_paths::generic_utf8_text(dir);
    }
    return {};
}
}// namespace kataglyphis::bundled_gstreamer
#endif

#if defined(__linux__)
#include <unistd.h>

#include <cstdlib>
#include <functional>

namespace {

void set_unless_set(const char *name, const std::string &value)
{
    if (::getenv(name) == nullptr) { ::setenv(name, value.c_str(), 1); }
}

auto registry_path(const std::string &plugins) -> std::string
{
    namespace paths = antfrastructure::install_paths;
    const auto cache = paths::user_directory(paths::UserDirectoryKind::Cache, "kataglyphis-gstreamer");
    if (!cache.has_value()) { return {}; }
    // One registry per installed copy: a shared one is rescanned whenever another GStreamer used it last.
    const std::filesystem::path &dir = *cache;
    std::error_code ignored;
    std::filesystem::create_directories(dir, ignored);
    return (dir / ("registry-" + std::to_string(std::hash<std::string>{}(plugins)) + ".bin")).string();
}

// Only the bundled plugins load; an in-process scan can register webrtcsink before its encoders, see AGENTS.md.
__attribute__((constructor)) void use_bundled_gstreamer()
{
    const std::string plugins = kataglyphis::bundled_gstreamer::plugin_dir();
    if (plugins.empty()) { return; }
    set_unless_set("GST_PLUGIN_PATH", plugins);
    set_unless_set("GST_PLUGIN_SYSTEM_PATH", "");
    set_unless_set("GST_PLUGIN_SYSTEM_PATH_1_0", "");
    const std::string scanner = std::filesystem::path(plugins).parent_path() / "libexec/gst-plugin-scanner";
    if (::access(scanner.c_str(), X_OK) == 0) {
        set_unless_set("GST_PLUGIN_SCANNER", scanner);
    } else {
        set_unless_set("GST_REGISTRY_FORK", "no");
    }
    const std::string registry = registry_path(plugins);
    if (!registry.empty()) { set_unless_set("GST_REGISTRY", registry); }
}

}// namespace
#endif

#if defined(_WIN32)
#include <gst/gst.h>
#include <mutex>

namespace kataglyphis::bundled_gstreamer {
void configure()
{
    static std::once_flag once;
    std::call_once(once, [] {
        const auto plugins = plugin_dir();
        if (plugins.empty()) { return; }
        g_setenv("GST_PLUGIN_PATH_1_0", plugins.c_str(), FALSE);
        g_setenv("GST_PLUGIN_SYSTEM_PATH_1_0", "", FALSE);
        // Beside the DLLs, whose folder resolves the scanner's imports.
        const auto scanner = library_dir().value_or(std::filesystem::path{}) / "gst-plugin-scanner.exe";
        std::error_code error;
        if (std::filesystem::is_regular_file(scanner, error) && !error) {
            const std::string path = antfrastructure::utf8_paths::generic_utf8_text(scanner);
            g_setenv("GST_PLUGIN_SCANNER_1_0", path.c_str(), FALSE);
        } else {
            g_setenv("GST_REGISTRY_FORK", "no", FALSE);
        }
    });
}
}// namespace kataglyphis::bundled_gstreamer
#endif
