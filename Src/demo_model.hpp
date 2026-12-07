#pragma once

#include "install_paths.hpp"

#include <filesystem>
#include <system_error>

namespace kataglyphis::demo {

// The configured model's file in the package directory beside the executable, else the configured path itself.
inline auto default_model_from_executable(const std::filesystem::path &executable,
  bool windows,
  bool required,
  const std::filesystem::path &configured,
  const std::filesystem::path &dir_from_private,
  const std::filesystem::path &dir_from_bin) -> std::filesystem::path
{
    if (executable.empty()) {
        if (required) { return {}; }
        return configured;
    }
    const auto directory = executable.parent_path();
    const auto file = configured.filename();
    const auto bundled = directory / (windows ? std::filesystem::path("models") : dir_from_private) / file;
    std::error_code error;
    if ((windows || !dir_from_private.empty()) && std::filesystem::is_regular_file(bundled, error) && !error) {
        return bundled;
    }
    const auto installed = directory / dir_from_bin / file;
    error.clear();
    if (!windows && !dir_from_bin.empty() && std::filesystem::is_regular_file(installed, error) && !error) {
        return installed;
    }
    if (required) { return bundled; }
    return configured;
}

inline auto default_model(const std::filesystem::path &configured) -> std::filesystem::path
{
#if defined(KATAGLYPHIS_BUNDLED_DEMO_MODEL)
    constexpr bool required = true;
#else
    constexpr bool required = false;
#endif
#if defined(KATAGLYPHIS_DEMO_MODEL_DIR_FROM_PRIVATE) && defined(KATAGLYPHIS_DEMO_MODEL_DIR_FROM_BIN)
    const std::filesystem::path from_private = KATAGLYPHIS_DEMO_MODEL_DIR_FROM_PRIVATE;
    const std::filesystem::path from_bin = KATAGLYPHIS_DEMO_MODEL_DIR_FROM_BIN;
#else
    const std::filesystem::path from_private;
    const std::filesystem::path from_bin;
#endif
#if defined(_WIN32)
    constexpr bool windows = true;
#else
    constexpr bool windows = false;
#endif
    const auto executable = antfrastructure::install_paths::executable_path().value_or(std::filesystem::path{});
    return default_model_from_executable(executable, windows, required, configured, from_private, from_bin);
}

}// namespace kataglyphis::demo
