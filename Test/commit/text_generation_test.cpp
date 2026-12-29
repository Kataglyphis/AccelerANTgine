#include "kataglyphis_test_support.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

import kataglyphis.onnx_inference;
import kataglyphis.text_generation;
import nlohmann.json;

namespace text = kataglyphis::text;
using kataglyphis::test::TempFolder;

namespace {

const std::filesystem::path kModelDir = kataglyphis::test::tiny_genai_model_dir();

struct Oracle
{
    std::string prompt;
    std::string continuation;
    std::vector<std::int32_t> ids;
};

// The generator's own expectation, so no number is retyped here.
auto oracle() -> Oracle
{
    std::ifstream stream(kModelDir / "fixture.json");
    const auto fixture = nlohmann::json::parse(stream);
    return { fixture.at("prompt").get<std::string>(),
        fixture.at("continuation").get<std::string>(),
        fixture.at("continuation_ids").get<std::vector<std::int32_t>>() };
}

auto user(std::string content) -> std::vector<text::ChatMessage> { return { { "user", std::move(content) } }; }

auto budget(std::size_t tokens) -> text::GenerationOptions
{
    text::GenerationOptions options;
    options.max_new_tokens = static_cast<int>(tokens);
    return options;
}

// Over the whole vocabulary the tiny model leaves about one token in a hundred off its successor chain.
constexpr std::size_t kSampledTokens = 32;

auto sampled(std::int32_t seed, double temperature = 1.0) -> text::GenerationOptions
{
    auto options = budget(kSampledTokens);
    options.temperature = temperature;
    options.top_k = 0;
    options.top_p = 1.0;
    options.seed = seed;
    return options;
}

auto successors(std::int32_t after, std::size_t count) -> std::vector<std::int32_t>
{
    std::vector<std::int32_t> ids(count);
    for (std::size_t i = 0; i < count; ++i) { ids[i] = after + 1 + static_cast<std::int32_t>(i); }
    return ids;
}

class TextGeneration : public ::testing::Test
{
  protected:
    void SetUp() override { ASSERT_TRUE(generator.initialize(kModelDir).has_value()); }

    text::TextGenerator generator;
    Oracle expected = oracle();
};

// U+00FF is the bytes C3 BF: greedy decoding counts from 0xBF to 0xFF, then emits the end token.
constexpr std::string_view kNearTheEnd = "\xC3\xBF";
constexpr std::size_t kTokensToTheEnd = 0x100 - 0xBF;

}// namespace

TEST_F(TextGeneration, GreedyDecodingYieldsTheFixtureContinuation)
{
    const auto result = generator.generate(user(expected.prompt), budget(expected.ids.size()));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->tokens, expected.ids);
    EXPECT_EQ(result->text, expected.continuation);
    EXPECT_EQ(result->prompt_tokens, expected.prompt.size());
    EXPECT_EQ(result->finish_reason, text::FinishReason::Length);
    EXPECT_GE(result->time_to_first_token_ms, 0.0);
    EXPECT_GT(result->decode_tokens_per_second, 0.0);
}

// A greedy turn continues the last generator when its prompt extends what that one holds; it must give what a fresh one gives.
TEST_F(TextGeneration, AContinuedGeneratorGivesTheTokensOfAFreshOne)
{
    const auto first = generator.generate(user(expected.prompt), budget(expected.ids.size()));
    ASSERT_TRUE(first.has_value());
    const std::vector<text::ChatMessage> second{
        { .role = "user", .content = expected.prompt },
        { .role = "assistant", .content = first->text },
        { .role = "user", .content = "ab" },
    };
    // Extending the first turn, asking it again, and a conversation that shares nothing with it.
    for (const auto &messages : { second, user(expected.prompt), user("xyz") }) {
        const auto continued = generator.generate(messages, budget(8));
        text::TextGenerator fresh;
        ASSERT_TRUE(fresh.initialize(kModelDir).has_value());
        const auto alone = fresh.generate(messages, budget(8));
        ASSERT_TRUE(continued.has_value());
        ASSERT_TRUE(alone.has_value());
        EXPECT_EQ(continued->tokens, alone->tokens) << messages.back().content;
        EXPECT_EQ(continued->text, alone->text) << messages.back().content;
        EXPECT_EQ(continued->finish_reason, alone->finish_reason) << messages.back().content;
    }
}

TEST_F(TextGeneration, StreamsEveryPieceInOrder)
{
    std::vector<std::string> pieces;
    const auto result = generator.generate(user(expected.prompt),
      budget(expected.ids.size()),
      [&pieces](std::string_view piece) { pieces.emplace_back(piece); });
    ASSERT_TRUE(result.has_value());
    std::string joined;
    for (const auto &piece : pieces) { joined += piece; }
    EXPECT_EQ(joined, expected.continuation);
    EXPECT_EQ(pieces.size(), expected.ids.size());
}

TEST_F(TextGeneration, TheChatTemplateJoinsEveryMessage)
{
    const std::vector<text::ChatMessage> messages{ { "system", expected.prompt.substr(0, 2) },
        { "user", expected.prompt.substr(2) } };
    const auto result = generator.generate(messages, budget(expected.ids.size()));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->prompt_tokens, expected.prompt.size());
    EXPECT_EQ(result->text, expected.continuation);
}

TEST_F(TextGeneration, TheEndTokenStopsBeforeTheBudget)
{
    const auto result = generator.generate(user(std::string(kNearTheEnd)), budget(kTokensToTheEnd + 10));
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->tokens.size(), kTokensToTheEnd);
    EXPECT_EQ(result->tokens.front(), 0xC0);
    EXPECT_EQ(result->tokens.back(), 0x100);
    EXPECT_EQ(result->finish_reason, text::FinishReason::Stop);
}

TEST_F(TextGeneration, CancelFromTheCallbackEndsAfterTheCurrentToken)
{
    const auto result = generator.generate(user(expected.prompt),
      budget(expected.ids.size()),
      [this](std::string_view /*piece*/) { generator.request_cancel(); });
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->tokens.size(), 1U);
    EXPECT_EQ(result->finish_reason, text::FinishReason::Cancelled);
}

TEST_F(TextGeneration, CancelFromAnotherThreadIsObserved)
{
    std::atomic<bool> first_piece{ false };
    std::atomic<bool> cancelled{ false };
    std::expected<text::GenerationResult, text::TextGenError> result =
      std::unexpected(text::TextGenError::NotInitialized);
    std::thread worker([&] {
        result = generator.generate(user(expected.prompt), budget(expected.ids.size()), [&](std::string_view) {
            first_piece.store(true);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (!cancelled.load() && std::chrono::steady_clock::now() < deadline) { std::this_thread::yield(); }
        });
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!first_piece.load() && std::chrono::steady_clock::now() < deadline) { std::this_thread::yield(); }
    generator.request_cancel();
    cancelled.store(true);
    worker.join();
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->finish_reason, text::FinishReason::Cancelled);
    EXPECT_EQ(result->tokens.size(), 1U);
}

TEST_F(TextGeneration, GreedyDecodingIgnoresTheSeedAndTheSamplingSettings)
{
    for (const std::int32_t seed : { 1, 2, 3, 4 }) {
        const auto result = generator.generate(user(expected.prompt), sampled(seed, 0.0));
        ASSERT_TRUE(result.has_value()) << seed;
        EXPECT_EQ(result->tokens, successors(expected.ids.front() - 1, kSampledTokens)) << seed;
    }
}

TEST_F(TextGeneration, ARepeatedSeedRepeatsTheSampledTokens)
{
    const auto first = generator.generate(user(expected.prompt), sampled(1));
    const auto second = generator.generate(user(expected.prompt), sampled(1));
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(first->tokens.size(), kSampledTokens);
    EXPECT_EQ(first->tokens, second->tokens);
}

TEST_F(TextGeneration, FourSeedsSampleAtLeastTwoSequences)
{
    std::set<std::vector<std::int32_t>> sequences;
    for (const std::int32_t seed : { 1, 2, 3, 4 }) {
        const auto result = generator.generate(user(expected.prompt), sampled(seed));
        ASSERT_TRUE(result.has_value()) << seed;
        EXPECT_GE(result->tokens.size(), 16U) << seed;
        sequences.insert(result->tokens);
    }
    EXPECT_GE(sequences.size(), 2U);
}

TEST_F(TextGeneration, AJsonSchemaHoldsTheOutput)
{
    auto options = budget(kSampledTokens);
    options.json_schema = kataglyphis::test::kTinyJsonSchema;
    const auto result = generator.generate(user(expected.prompt), options);
    ASSERT_TRUE(result.has_value());
    const auto parsed = nlohmann::json::parse(result->text);
    ASSERT_TRUE(parsed.is_object());
    EXPECT_EQ(parsed.size(), 1U);
    ASSERT_TRUE(parsed.contains("a") && parsed.at("a").is_string());
    EXPECT_LE(parsed.at("a").get<std::string>().size(), 3U);
    EXPECT_EQ(result->text, kataglyphis::test::kTinyJsonSchemaOutput);
    EXPECT_EQ(result->finish_reason, text::FinishReason::Stop);
}

TEST_F(TextGeneration, AStopStringEndsGenerationBeforeIt)
{
    auto options = budget(expected.ids.size());
    options.stop = { "zz", expected.continuation.substr(2, 2) };
    std::string streamed;
    const auto result =
      generator.generate(user(expected.prompt), options, [&streamed](std::string_view piece) { streamed += piece; });
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->text, expected.continuation.substr(0, 2));
    EXPECT_EQ(streamed, result->text);
    EXPECT_EQ(result->tokens, expected.ids);
    EXPECT_EQ(result->finish_reason, text::FinishReason::Stop);
}

TEST_F(TextGeneration, AStopStringThatNeverCompletesReleasesTheHeldText)
{
    auto options = budget(expected.ids.size());
    options.stop = { expected.continuation.substr(expected.continuation.size() - 1) + "!" };
    std::string streamed;
    const auto result =
      generator.generate(user(expected.prompt), options, [&streamed](std::string_view piece) { streamed += piece; });
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->text, expected.continuation);
    EXPECT_EQ(streamed, expected.continuation);
    EXPECT_EQ(result->finish_reason, text::FinishReason::Length);
}

TEST_F(TextGeneration, ASchemaThatIsNoJsonObjectIsInvalidAndOneTheGeneratorRefusesIsItsFailure)
{
    // The caller's mistake, refused before the engine: the same answer OxidANT gives.
    for (const char *no_object : { "[]", "{", "\"object\"", "7" }) {
        auto options = budget(1);
        options.json_schema = no_object;
        EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), options)),
          text::TextGenError::InvalidOptions)
          << no_object;
    }
    // An object the grammar compiler refuses is the generator's failure, not an option the caller got wrong.
    auto options = budget(1);
    options.json_schema = R"({"type":"object","properties":{"a":{"$ref":"#/definitions/nowhere"}},"required":["a"]})";
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), options)),
      text::TextGenError::GenerationFailed);
}

TEST_F(TextGeneration, ANegativeSeedOrAnEmptyStopStringIsInvalid)
{
    auto negative = budget(1);
    negative.seed = -1;
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), negative)),
      text::TextGenError::InvalidOptions);
    auto empty_stop = budget(1);
    empty_stop.stop = { "" };
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), empty_stop)),
      text::TextGenError::InvalidOptions);
}

TEST_F(TextGeneration, EmptyMessagesOrNoBudgetAreInvalid)
{
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate({}, budget(1))), text::TextGenError::InvalidOptions);
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), budget(0))),
      text::TextGenError::InvalidOptions);
}

TEST_F(TextGeneration, AModelDirectoryWithLettersOutsideAsciiLoads)
{
    // The path a Windows user called Jörg has: GenAI takes UTF-8, not the ANSI code page.
    const TempFolder directory(kataglyphis::test::outside_ascii_name("kataglyphis-genai"));
    std::filesystem::copy(kModelDir, directory.path(), std::filesystem::copy_options::recursive);
    text::TextGenerator moved_in;
    ASSERT_TRUE(moved_in.initialize(directory.path()).has_value());
    const auto result = moved_in.generate(user(expected.prompt), budget(expected.ids.size()));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->tokens, expected.ids);
}

TEST_F(TextGeneration, TextThatIsNotPlainUtf8IsInvalidInsteadOfAnAbort)
{
    // Latin-1, a cut sequence, an overlong form and a NUL: the first three ended the process in the JSON writer.
    for (const std::string broken : { std::string("gr\xFC\xDF"
                                                  "e"),
           std::string("\xE2\x82"),
           std::string("\xC0\xAF"),
           std::string("a\0b", 3) }) {
        EXPECT_EQ(
          kataglyphis::test::error_of(generator.generate(user(broken), budget(1))), text::TextGenError::InvalidOptions);
        EXPECT_EQ(kataglyphis::test::error_of(generator.generate({ { broken, "hi" } }, budget(1))),
          text::TextGenError::InvalidOptions);
        auto stop = budget(1);
        stop.stop = { broken };
        EXPECT_EQ(kataglyphis::test::error_of(generator.generate(user(expected.prompt), stop)),
          text::TextGenError::InvalidOptions);
    }
    // Four-byte and three-byte text still goes through.
    EXPECT_TRUE(generator.generate(user("\xF0\x9F\x90\x88 \xE2\x82\xAC"), budget(1)).has_value());
}

TEST_F(TextGeneration, IsInitializedAnswersDuringAGenerationEvenFromItsCallback)
{
    // The callback runs inside generate's lock; a query that took the same lock never returned.
    std::size_t asked = 0;
    const auto result = generator.generate(user(expected.prompt), budget(2), [&](std::string_view) {
        EXPECT_TRUE(generator.is_initialized());
        ++asked;
    });
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(asked, 2U);
}

// A chat of plain roles and texts names no calls, so its tool turn goes to the template like any other.
TEST_F(TextGeneration, AToolTurnGoesToTheChatTemplate)
{
    const auto result = generator.generate({ { "user", "abc" }, { "tool", "d" } }, budget(2));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->text, "ef");
    EXPECT_EQ(result->prompt_tokens, 4U);
}

TEST_F(TextGeneration, AThinkingBlockStaysOutOfTheTextAndItsPieces)
{
    auto options = budget(64);
    options.json_schema = R"({"const":"<think>a</think>b"})";
    std::string streamed;
    const auto result =
      generator.generate(user("abc"), options, [&](std::string_view piece) { streamed.append(piece); });
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->text, R"("b")");
    EXPECT_EQ(streamed, result->text);
    // The ids are the model's, its thinking included: 19 characters and the end token.
    EXPECT_EQ(result->tokens.size(), 20U);
    // An end tag alone makes everything before it thinking, although those pieces are out by then.
    options.json_schema = R"({"const":"a</think>b"})";
    const auto unopened = generator.generate(user("abc"), options);
    ASSERT_TRUE(unopened.has_value());
    EXPECT_EQ(unopened->text, "b\"");
}

TEST_F(TextGeneration, OptionsAndTextNoGeneratorCanTakeAreInvalidOnEveryPath)
{
    auto negative_top_k = budget(4);
    negative_top_k.top_k = -1;
    auto nested = budget(4);
    nested.json_schema = std::string(R"({"const":)") + std::string(200, '[') + std::string(200, ']') + "}";
    for (const auto &options : { negative_top_k, nested }) {
        EXPECT_EQ(
          kataglyphis::test::error_of(generator.generate(user("abc"), options)), text::TextGenError::InvalidOptions);
    }
    // An encoded surrogate and an overlong slash.
    for (const char *broken : { "\xED\xA0\x80", "\xE0\x80\xAF" }) {
        EXPECT_EQ(
          kataglyphis::test::error_of(generator.generate(user(broken), budget(1))), text::TextGenError::InvalidOptions);
    }
}

TEST_F(TextGeneration, ARefusalLeavesNoWordsAndAFailedLoadKeepsTheModel)
{
    EXPECT_EQ(
      kataglyphis::test::error_of(generator.initialize(kModelDir / "absent")), text::TextGenError::ModelLoadFailed);
    EXPECT_FALSE(generator.last_error().empty());
    EXPECT_TRUE(generator.is_initialized());
    EXPECT_EQ(kataglyphis::test::error_of(generator.generate({}, budget(1))), text::TextGenError::InvalidOptions);
    EXPECT_EQ(generator.last_error(), "");
    EXPECT_TRUE(generator.generate(user("abc"), budget(1)).has_value());
}

TEST(TextGenerationSetup, TheDecoderTakesHalfTheOrtThreadRuleUnlessTheModelSetsItsOwn)
{
    const TempFolder folder("kataglyphis-text-threads");
    const auto &dir = folder.path();
    const auto write = [&dir](std::string_view json) -> void {
        ASSERT_TRUE(kataglyphis::test::write_file(dir / "genai_config.json", json));
    };
    write(R"({"model": {"decoder": {"session_options": {}}}})");
    const auto rule = text::text_intra_op_threads(dir);
    ASSERT_TRUE(rule.has_value());
    EXPECT_EQ(*rule, std::clamp(kataglyphis::inference::shipped_ort_threads() / 2, 1, 4));
    write(R"({"model": {"decoder": {"session_options": {"intra_op_num_threads": 3}}}})");
    EXPECT_FALSE(text::text_intra_op_threads(dir).has_value());
    // An unreadable config is GenAI's to refuse at load; the rule still holds for the count.
    write("{");
    EXPECT_EQ(text::text_intra_op_threads(dir), rule);
}

TEST(TextGenerationSetup, TheModelLiesBesideTheSuiteForAStagedOrMovedBuild)
{
    const auto beside = kataglyphis::test::executable_dir();
    EXPECT_TRUE(beside.is_absolute()) << beside;
    EXPECT_TRUE(std::filesystem::exists(beside / "test-models" / "tiny-genai" / "genai_config.json")) << beside;
}

TEST(TextGenerationSetup, AnUninitializedGeneratorRefuses)
{
    text::TextGenerator generator;
    EXPECT_FALSE(generator.is_initialized());
    EXPECT_EQ(
      kataglyphis::test::error_of(generator.generate(user("a"), budget(1))), text::TextGenError::NotInitialized);
}

TEST(TextGenerationSetup, AProviderGenAiHasNoRouteToIsUnavailableBeforeAnyLoad)
{
    std::vector providers{ text::ExecutionProvider::Xnnpack,
        text::ExecutionProvider::Dnnl,
        text::ExecutionProvider::Qnn,
        text::ExecutionProvider::SpacemiT };
    // GenAI takes MIGraphX where ONNX Runtime has its plugin.
    if (!kataglyphis::inference::provider_available(text::ExecutionProvider::MigraphX)) {
        providers.push_back(text::ExecutionProvider::MigraphX);
    }
    for (const auto provider : providers) {
        text::TextGenerator generator;
        const auto result = generator.initialize(kataglyphis::test::missing_path("tiny-genai"), provider);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), text::TextGenError::ProviderUnavailable);
    }
}

TEST(TextGenerationSetup, CudaWithoutItsPluginModuleIsUnavailableAndNamesTheModule)
{
    text::TextGenerator generator;
    const auto loaded = generator.initialize(kModelDir, text::ExecutionProvider::Cuda);
    EXPECT_EQ(generator.is_initialized(), loaded.has_value());
    // With the module in place the card decides.
    if (kataglyphis::inference::provider_available(text::ExecutionProvider::Cuda)) { return; }
    EXPECT_EQ(kataglyphis::test::error_of(loaded), text::TextGenError::ProviderUnavailable);
    EXPECT_NE(generator.last_error().find("onnxruntime_providers_cuda"), std::string::npos) << generator.last_error();
}

TEST(TextGenerationSetup, AMissingModelDirectoryFailsToLoad)
{
    text::TextGenerator generator;
    EXPECT_EQ(
      kataglyphis::test::error_of(generator.initialize(kModelDir / "absent")), text::TextGenError::ModelLoadFailed);
    EXPECT_FALSE(generator.is_initialized());
}

TEST(TextGenerationSetup, EveryErrorHasItsOwnMessage)
{
    std::set<std::string_view> messages;
    for (const auto error : { text::TextGenError::LibraryUnavailable,
           text::TextGenError::ModelLoadFailed,
           text::TextGenError::ProviderUnavailable,
           text::TextGenError::TokenizerFailed,
           text::TextGenError::ChatTemplateFailed,
           text::TextGenError::EncodeFailed,
           text::TextGenError::InvalidOptions,
           text::TextGenError::GenerationFailed,
           text::TextGenError::NotInitialized,
           text::TextGenError::JsonSchemaUnsupported,
           text::TextGenError::ContextLengthExceeded }) {
        EXPECT_FALSE(text::to_string(error).empty());
        messages.insert(text::to_string(error));
    }
    EXPECT_EQ(messages.size(), 11U);
}

// The hub's fixture.json cases (ANTfrastructure CON237): each request's answer or its error kind, as every binding replays them.
TEST_F(TextGeneration, EveryFixtureCaseAnswersAsTheHubSays)
{
    std::ifstream stream(kModelDir / "fixture.json");
    const auto cases = nlohmann::json::parse(stream).at("cases");
    ASSERT_GE(cases.size(), 12U);
    for (const auto &item : cases) {
        const auto name = item.at("name").get<std::string>();
        std::vector<text::ChatMessage> messages;
        for (const auto &message : item.at("messages")) {
            messages.push_back({ message.at("role").get<std::string>(), message.at("content").get<std::string>() });
        }
        auto options = budget(item.at("options").at("max_new_tokens").get<std::size_t>());
        options.json_schema = item.at("options").value("json_schema", std::string{});
        // JSON holds no NaN: the hub writes the string "NaN" for one (ANTfrastructure CON288 (c)).
        const auto &temperature = item.at("options").value("temperature", nlohmann::json(0.0));
        options.temperature = temperature.is_string() ? std::nan("") : temperature.get<double>();
        options.stop = item.at("options").value("stop", std::vector<std::string>{});
        const auto result = generator.generate(messages, options);
        const auto &expect = item.at("expect");
        if (expect.contains("error")) {
            const auto kind = expect.at("error").get<std::string>();
            const std::map<std::string, text::TextGenError> kinds{ { "invalid_options",
                                                                     text::TextGenError::InvalidOptions },
                { "generation_failed", text::TextGenError::GenerationFailed },
                { "context_length_exceeded", text::TextGenError::ContextLengthExceeded } };
            ASSERT_TRUE(kinds.contains(kind)) << name << ": " << kind;
            const auto wanted = kinds.at(kind);
            EXPECT_EQ(kataglyphis::test::error_of(result), wanted) << name;
            continue;
        }
        ASSERT_TRUE(result.has_value()) << name;
        EXPECT_EQ(result->text, expect.at("text").get<std::string>()) << name;
        const auto finish = result->finish_reason == text::FinishReason::Length ? "length" : "stop";
        EXPECT_EQ(finish, expect.at("finish").get<std::string>()) << name;
        if (expect.contains("ids")) {
            EXPECT_EQ(result->tokens, expect.at("ids").get<std::vector<std::int32_t>>()) << name;
        }
    }
}
