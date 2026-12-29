#include "kataglyphis_test_support.h"
#include "oxidant_bridge/diagnostics.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string_view>

import kataglyphis.onnx_inference;
import kataglyphis.text_generation;

namespace bridge = kataglyphis::oxidant::accel;

// The crate is linked into every build; a call fails the link if it ever goes missing.
TEST(OxidantBridge, NamesItsVersion) { EXPECT_FALSE(bridge::diagnostics::oxidant_version().empty()); }

// OxidANT halves its own copy of the ORT thread rule, which the detector's sessions take from the hub: both must agree.
TEST(OxidantBridge, ItsThreadRuleIsTheDetectorsHalved)
{
    constexpr int kMaxTextThreads = 4;
    const int halved = std::clamp(kataglyphis::inference::shipped_ort_threads() / 2, 1, kMaxTextThreads);
    const kataglyphis::test::TempFolder folder("kataglyphis-bridge-threads");
    const auto threads_for = [&folder](std::string_view json) {
        EXPECT_TRUE(kataglyphis::test::write_file(folder.path() / "genai_config.json", json));
        return kataglyphis::text::text_intra_op_threads(folder.path());
    };
    EXPECT_EQ(threads_for(R"({"model": {"decoder": {"session_options": {}}}})"), halved);
    EXPECT_EQ(threads_for("{"), halved);
    // Any count is the model's own, a negative one too.
    EXPECT_EQ(threads_for(R"({"model": {"decoder": {"session_options": {"intra_op_num_threads": 3}}}})"), std::nullopt);
    EXPECT_EQ(
      threads_for(R"({"model": {"decoder": {"session_options": {"intra_op_num_threads": -1}}}})"), std::nullopt);
}
