module;

#include <expected>
#include <filesystem>
#include <initializer_list>
#include <string>

export module kataglyphis.config_file;

import kataglyphis.config_error;

// What the JSON and the TOML loader share.
export namespace kataglyphis::config {

// The file's text; FileNotFound for a missing file, a path the system refuses, a folder and a device.
[[nodiscard]] auto read_config_text(const std::filesystem::path &config_path)
  -> std::expected<std::string, ConfigError>;

// The first failure in field order; the caller has read every field by then.
[[nodiscard]] auto first_error(std::initializer_list<std::expected<void, ConfigError>> results)
  -> std::expected<void, ConfigError>;

}// namespace kataglyphis::config
