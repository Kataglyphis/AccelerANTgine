#include "kataglyphis_test_support.h"

#include "install_paths.hpp"

#include <filesystem>

namespace kataglyphis::test {

auto executable_dir() -> std::filesystem::path
{ return antfrastructure::install_paths::executable_directory().value_or(std::filesystem::current_path()); }

}// namespace kataglyphis::test
