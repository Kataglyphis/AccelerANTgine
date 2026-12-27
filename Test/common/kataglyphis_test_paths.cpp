#include "kataglyphis_test_support.h"

#include "install_paths.hpp"
#include "utf8_path.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace kataglyphis::test {

auto executable_dir() -> std::filesystem::path
{ return antfrastructure::install_paths::executable_directory().value_or(std::filesystem::current_path()); }

auto executable_path() -> std::filesystem::path
{ return antfrastructure::install_paths::executable_path().value_or(std::filesystem::path()); }

auto outside_ascii_name(std::string_view stem) -> std::filesystem::path
{ return antfrastructure::utf8_paths::path_from_utf8(std::string(stem).append(kOutsideAsciiUtf8)); }

}// namespace kataglyphis::test
