#include "demo_model.hpp"
#include "temp_files.hpp"

#include <gtest/gtest.h>

#include <filesystem>

namespace fs = std::filesystem;
namespace demo = kataglyphis::demo;
using antfrastructure::temp_files::TempFolder;
using antfrastructure::temp_files::write_file;

namespace {
struct PackageTree : TempFolder
{
    PackageTree() : TempFolder("kataglyphis-demo-model")
    {
        fs::create_directories(path() / "bin");
        fs::create_directories(path() / "share/models");
    }
};
}// namespace

TEST(DemoModel, TheConfiguredFileIsLookedUpInThePackageDirectory)
{
    const PackageTree tree;
    const fs::path configured = "models/other_detector.onnx";
    const auto executable = tree.path() / "bin/demo";
    write_file(tree.path() / "share/models/other_detector.onnx", "x");
    const auto found =
      demo::default_model_from_executable(executable, false, true, configured, "../lib", "../share/models");
    EXPECT_EQ(found, tree.path() / "bin/../share/models/other_detector.onnx");
}

TEST(DemoModel, AnUnpackagedDemoUsesTheConfiguredPathAsItIs)
{
    const PackageTree tree;
    const fs::path configured = "models/other_detector.onnx";
    EXPECT_EQ(
      demo::default_model_from_executable(tree.path() / "bin/demo", false, false, configured, {}, {}), configured);
    EXPECT_EQ(demo::default_model_from_executable({}, false, false, configured, {}, {}), configured);
}

TEST(DemoModel, APackagedDemoNeverFallsBackToTheWorkingDirectory)
{
    const PackageTree tree;
    const fs::path configured = "models/other_detector.onnx";
    EXPECT_TRUE(demo::default_model_from_executable({}, false, true, configured, "../lib", "../share/models").empty());
    const auto missing = demo::default_model_from_executable(
      tree.path() / "bin/demo", false, true, configured, "../lib", "../share/models");
    EXPECT_EQ(missing.filename(), configured.filename());
    EXPECT_TRUE(missing.is_absolute());
}
