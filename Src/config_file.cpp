module;

#include <expected>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#include <utility>

#include "file_read.hpp"

module kataglyphis.config_file;

import kataglyphis.log;

namespace kataglyphis::config {

auto read_config_text(const std::filesystem::path &config_path) -> std::expected<std::string, ConfigError>
{
    // The throwing overload aborts without exceptions; a path the system refuses (ENAMETOOLONG, EACCES) is not found.
    std::error_code unreadable;
    if (!std::filesystem::exists(config_path, unreadable)) {
        if (unreadable) {
            log::warning("config: {} cannot be read: {}", log::path_text(config_path), unreadable.message());
        }
        return std::unexpected(ConfigError::FileNotFound);
    }

    // A directory or a device (con, /dev/tty) would open and then never end; the hub's reader refuses both.
    auto text = antfrastructure::file_read::read_text(config_path);
    if (!text) { return std::unexpected(ConfigError::FileNotFound); }
    return *std::move(text);
}

auto first_error(std::initializer_list<std::expected<void, ConfigError>> results) -> std::expected<void, ConfigError>
{
    for (const auto &result : results) {
        if (!result) { return std::unexpected(result.error()); }
    }
    return {};
}

}// namespace kataglyphis::config
