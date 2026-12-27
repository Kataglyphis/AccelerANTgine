#include "kataglyphis_test_support.h"
#include "oxidant_bridge/diagnostics.h"
#include "oxidant_bridge/text.h"
#include "utf8_path.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

import kataglyphis.text_generation;

namespace bridge = kataglyphis::oxidant::accel;

// The crate is linked into every build; a call fails the link if it ever goes missing.
TEST(OxidantBridge, NamesItsVersion) { EXPECT_FALSE(bridge::diagnostics::oxidant_version().empty()); }

TEST(OxidantBridge, FindsTheChainGenAi) { EXPECT_TRUE(bridge::text::genai_available()); }

// Two implementations of one rule until the C++ engine goes: a load on either must take the same threads.
TEST(OxidantBridge, ItsThreadRuleIsTheCppEngines)
{
    const kataglyphis::test::TempFolder folder("kataglyphis-bridge-threads");
    for (const std::string_view json : { R"({"model": {"decoder": {"session_options": {}}}})",
           R"({"model": {"decoder": {"session_options": {"intra_op_num_threads": 3}}}})",
           "{" }) {
        ASSERT_TRUE(kataglyphis::test::write_file(folder.path() / "genai_config.json", json));
        const auto path = antfrastructure::utf8_paths::utf8_bytes(folder.path());
        EXPECT_EQ(bridge::text::text_intra_op_threads({ path.data(), path.size() }),
          kataglyphis::text::text_intra_op_threads(folder.path()).value_or(0))
          << json;
    }
    // A negative count is no thread count to the C++ engine, but the model's own to OxidANT.
    ASSERT_TRUE(kataglyphis::test::write_file(folder.path() / "genai_config.json",
      R"({"model": {"decoder": {"session_options": {"intra_op_num_threads": -1}}}})"));
    const auto path = antfrastructure::utf8_paths::utf8_bytes(folder.path());
    EXPECT_GT(kataglyphis::text::text_intra_op_threads(folder.path()).value_or(0), 0);
    EXPECT_EQ(bridge::text::text_intra_op_threads({ path.data(), path.size() }), 0);
}
