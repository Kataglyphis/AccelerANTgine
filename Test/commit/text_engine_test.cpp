// Both text engines over the same requests: KATAGLYPHIS_TEXT_ENGINE is read once per process, so each runs in its own.
#include "environment.hpp"
#include "kataglyphis_test_support.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

import kataglyphis.onnx_inference;
import kataglyphis.text_generation;
import nlohmann.json;

namespace text = kataglyphis::text;
using antfrastructure::environment::ScopedVariable;
using kataglyphis::test::TempFolder;

namespace {

constexpr const char *kEngine = "KATAGLYPHIS_TEXT_ENGINE";
// Where the child process of a comparison leaves its transcript.
constexpr const char *kTranscriptPath = "KATAGLYPHIS_TEXT_TRANSCRIPT";

using Transcript = std::map<std::string, nlohmann::json>;

auto user(std::string content) -> std::vector<text::ChatMessage> { return { { "user", std::move(content) } }; }

auto budget(int tokens) -> text::GenerationOptions
{
    text::GenerationOptions options;
    options.max_new_tokens = tokens;
    return options;
}

auto file_text(const std::filesystem::path &path) -> std::string
{
    std::ifstream stream(path, std::ios::binary);
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}

// Bytes over ASCII as \xNN: an answer may be no UTF-8, which JSON cannot hold.
auto readable(std::string_view text) -> std::string
{
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::string out;
    for (const char raw : text) {
        const auto byte = static_cast<unsigned char>(raw);
        if (byte < 0x80U) {
            out += raw;
        } else {
            out.append("\\x").append(1, kDigits[byte >> 4U]).append(1, kDigits[byte & 0xFU]);
        }
    }
    return out;
}

// GenAI's words name the source line that threw, a path of its own build tree; only the text before it is compared.
auto first_line(const std::string &text) -> std::string { return text.substr(0, text.find('\n')); }

// Every answer of one process's engine, under the request's name; figures of speed are left out.
class Recorder
{
  public:
    explicit Recorder(const std::filesystem::path &model_dir)
    { record_load("load", generator.initialize(model_dir), generator); }

    void record_load(const std::string &name,
      const std::expected<void, text::TextGenError> &loaded,
      const text::TextGenerator &loader,
      bool words = true)
    {
        nlohmann::json entry;
        entry["error"] = loaded ? "" : std::string(text::to_string(loaded.error()));
        // Where the words are the platform's, only that there are some.
        entry["last_error"] = words || loader.last_error().empty() ? first_line(loader.last_error()) : "some words";
        entry["initialized"] = loader.is_initialized();
        add(name, std::move(entry));
    }

    void ask(const std::string &name,
      const std::vector<text::ChatMessage> &messages,
      const text::GenerationOptions &options,
      std::size_t cancel_after = 0)
    {
        std::vector<std::string> pieces;
        const auto result = generator.generate(messages, options, [&](std::string_view piece) {
            pieces.push_back(readable(piece));
            if (pieces.size() == cancel_after) { generator.request_cancel(); }
        });
        nlohmann::json entry;
        entry["error"] = result ? "" : std::string(text::to_string(result.error()));
        entry["last_error"] = first_line(generator.last_error());
        entry["pieces"] = pieces;
        if (result) {
            entry["text"] = readable(result->text);
            entry["tokens"] = result->tokens;
            entry["finish"] = static_cast<int>(result->finish_reason);
            entry["prompt_tokens"] = result->prompt_tokens;
        }
        add(name, std::move(entry));
    }

    text::TextGenerator generator;
    Transcript transcript;

  private:
    void add(const std::string &name, nlohmann::json entry)
    { EXPECT_TRUE(transcript.emplace(name, std::move(entry)).second) << "two requests are called " << name; }
};

// The hub's fixture.json cases, as every text binding replays them.
void ask_fixture_cases(Recorder &recorder, const std::filesystem::path &model_dir)
{
    const auto cases = nlohmann::json::parse(file_text(model_dir / "fixture.json")).at("cases");
    EXPECT_GE(cases.size(), 12U);
    for (const auto &item : cases) {
        std::vector<text::ChatMessage> messages;
        for (const auto &message : item.at("messages")) {
            messages.push_back({ message.at("role").get<std::string>(), message.at("content").get<std::string>() });
        }
        const auto &given = item.at("options");
        auto options = budget(given.at("max_new_tokens").get<int>());
        options.json_schema = given.value("json_schema", std::string{});
        options.stop = given.value("stop", std::vector<std::string>{});
        const auto &temperature = given.value("temperature", nlohmann::json(0.0));
        options.temperature = temperature.is_string() ? std::nan("") : temperature.get<double>();
        recorder.ask("fixture: " + item.at("name").get<std::string>(), messages, options);
    }
}

// ModelANT's text-generation-v1 on the released model, where the build fetched it.
void ask_contract_cases([[maybe_unused]] Transcript &transcript)
{
#ifdef KATAGLYPHIS_TEXT_CONTRACT_MODEL
    Recorder recorder(KATAGLYPHIS_TEXT_CONTRACT_MODEL);
    const auto contract = nlohmann::json::parse(file_text(KATAGLYPHIS_TEXT_CONTRACT));
    for (const auto &item : contract.at("cases")) {
        if (item.at("model") != "smollm2_135m_instruct-cpu") { continue; }
        const auto &message = item.at("messages").at(0);
        const std::vector<text::ChatMessage> messages{ { message.at("role").get<std::string>(),
          message.at("content").get<std::string>() } };
        recorder.ask(item.at("name").get<std::string>(), messages, budget(item.at("max_new_tokens").get<int>()));
        EXPECT_EQ(recorder.transcript.at(item.at("name").get<std::string>()).at("tokens"), item.at("expected_ids"));
        auto turns = messages;
        turns.push_back({ "assistant", "Paris." });
        turns.push_back({ "user", "And of Italy?" });
        recorder.ask("a second turn", turns, budget(16));
        auto sampled = budget(16);
        sampled.temperature = 0.8;
        sampled.top_p = 0.9;
        sampled.seed = 7;
        recorder.ask("sampled with a seed", messages, sampled);
    }
    for (auto &[name, entry] : recorder.transcript) { transcript.emplace("contract: " + name, std::move(entry)); }
#endif
}

void ask_stop_strings(Recorder &recorder)
{
    const std::map<std::string, std::vector<std::string>> stops{
        { "stop: the first of two", { "zz", "fg" } },
        { "stop: one that never completes", { "g!" } },
        { "stop: two that overlap", { "efg", "ef" } },
        { "stop: at the first token", { "d" } },
        { "stop: an empty string", { "" } },
    };
    for (const auto &[name, stop] : stops) {
        auto options = budget(4);
        options.stop = stop;
        recorder.ask(name, user("abc"), options);
    }
}

void ask_sampled(Recorder &recorder)
{
    for (const std::int32_t seed : { 1, 2, 3, 4 }) {
        auto options = budget(32);
        options.temperature = 1.0;
        options.top_k = 0;
        options.seed = seed;
        recorder.ask("seed " + std::to_string(seed), user("abc"), options);
        options.temperature = 0.0;
        recorder.ask("greedy with seed " + std::to_string(seed), user("abc"), options);
    }
    auto negative = budget(1);
    negative.seed = -1;
    recorder.ask("a negative seed", user("abc"), negative);
    auto infinite = budget(1);
    infinite.top_p = HUGE_VAL;
    recorder.ask("an infinite top_p", user("abc"), infinite);
}

// A greedy turn continues the generator the last one left; the engines must keep and drop it at the same turns.
void ask_turns(Recorder &recorder)
{
    const std::vector<text::ChatMessage> second{ { "user", "abc" }, { "assistant", "defg" }, { "user", "ab" } };
    recorder.ask("turn 1", user("abc"), budget(4));
    recorder.ask("turn 2 extends it", second, budget(8));
    recorder.ask("turn 3 repeats turn 1", user("abc"), budget(4));
    recorder.ask("turn 4 is cancelled", user("abc"), budget(8), 2);
    recorder.ask("turn 5 follows the cancel", user("abcdef"), budget(8));
    recorder.ask("turn 6 is refused", {}, budget(8));
    recorder.ask("turn 7 shares nothing", user("xyz"), budget(8));
    recorder.generator.request_cancel();
    recorder.ask("turn 8 after a cancel between turns", user("xyz"), budget(8));
}

void ask_text(Recorder &recorder)
{
    // U+00FF is the bytes C3 BF: greedy decoding counts to 0xFF, then emits the end token.
    recorder.ask("text: to the end token", user("\xC3\xBF"), budget(100));
    recorder.ask("text: four and three bytes", user("\xF0\x9F\x90\x88 \xE2\x82\xAC"), budget(2));
    recorder.ask("text: an answer that is no UTF-8", user("\xC3\x80"), budget(2));
    recorder.ask("text: Latin-1", user("gr\xFC\xDF"), budget(1));
    recorder.ask("text: a cut sequence", user("\xE2\x82"), budget(1));
    recorder.ask("text: an overlong slash", user("\xC0\xAF"), budget(1));
    recorder.ask("text: three roles", { { "system", "a" }, { "assistant", "b" }, { "user", "c" } }, budget(4));
    auto schema = budget(32);
    schema.json_schema = kataglyphis::test::kTinyJsonSchema;
    recorder.ask("schema: one string", user("abc"), schema);
    schema.json_schema = "{";
    recorder.ask("schema: cut short", user("abc"), schema);
}

void ask_loads(Recorder &recorder, const std::filesystem::path &model_dir)
{
    text::TextGenerator empty;
    EXPECT_FALSE(empty.is_initialized());
    const auto refused = empty.generate(user("abc"), budget(1));
    recorder.record_load("generate before a load", refused.transform([](const auto &) {}), empty);
    recorder.record_load("load: XNNPACK", empty.initialize(model_dir, text::ExecutionProvider::Xnnpack), empty);
    recorder.record_load("load: DNNL", empty.initialize(model_dir, text::ExecutionProvider::Dnnl), empty);
    recorder.record_load("load: a missing directory", empty.initialize(model_dir / "absent"), empty);
    recorder.record_load("load: after the refusals", empty.initialize(model_dir), empty);
    recorder.record_load("load: a missing directory keeps the model", empty.initialize(model_dir / "absent"), empty);
}

// Where the engines part; docs/source/text_generation.rst names each. A new row needs its line there.
struct Difference
{
    std::string name;
    nlohmann::json cpp;
    nlohmann::json oxidant;
};

auto refused(text::TextGenError error, const std::string &last_error = {}) -> nlohmann::json
{ return { { "error", text::to_string(error) }, { "last_error", last_error }, { "pieces", nlohmann::json::array() } }; }

auto unloaded(text::TextGenError error, const std::string &last_error) -> nlohmann::json
{ return { { "error", text::to_string(error) }, { "last_error", last_error }, { "initialized", false } }; }

struct Answer
{
    std::vector<std::string> pieces;
    std::string text;
    std::vector<int> tokens;
    text::FinishReason finish{ text::FinishReason::Length };
    int prompt_tokens = 3;
};

auto answered(const Answer &answer) -> nlohmann::json
{
    return { { "error", "" },
        { "last_error", "" },
        { "pieces", answer.pieces },
        { "text", answer.text },
        { "tokens", answer.tokens },
        { "finish", static_cast<int>(answer.finish) },
        { "prompt_tokens", answer.prompt_tokens } };
}

void ask_differences(Recorder &recorder, const std::filesystem::path &model_dir)
{
    auto negative_top_k = budget(4);
    negative_top_k.top_k = -1;
    recorder.ask("differs: a negative top_k in a greedy call", user("abc"), negative_top_k);
    recorder.ask("differs: an encoded surrogate", user("\xED\xA0\x80"), budget(1));
    recorder.ask("differs: an overlong slash of three bytes", user("\xE0\x80\xAF"), budget(1));
    recorder.ask("differs: a tool message", { { "user", "abc" }, { "tool", "d" } }, budget(2));
    auto constant = budget(64);
    constant.json_schema = R"({"const":"<think>a</think>b"})";
    recorder.ask("differs: a thinking block", user("abc"), constant);
    constant.json_schema = R"({"const":"a</think>b"})";
    recorder.ask("differs: the end of a thinking block alone", user("abc"), constant);
    auto nested = budget(4);
    nested.json_schema = std::string(R"({"const":)") + std::string(200, '[') + std::string(200, ']') + "}";
    recorder.ask("differs: a schema nested 200 deep", user("abc"), nested);

    text::TextGenerator failed;
    EXPECT_FALSE(failed.initialize(model_dir / "absent"));
    recorder.record_load("differs: a refused provider after a failed load",
      failed.initialize(model_dir, text::ExecutionProvider::Xnnpack),
      failed,
      false);
    // With the module in place the card decides.
    if (!kataglyphis::inference::provider_available(text::ExecutionProvider::MigraphX)) {
        text::TextGenerator migraphx;
        recorder.record_load("differs: MIGraphX without its plugin",
          migraphx.initialize(model_dir, text::ExecutionProvider::MigraphX),
          migraphx,
          false);
    }
    if (!kataglyphis::inference::provider_available(text::ExecutionProvider::Cuda)) {
        text::TextGenerator cuda;
        recorder.record_load("differs: CUDA without its plugin and without the model",
          cuda.initialize(model_dir / "absent", text::ExecutionProvider::Cuda),
          cuda,
          false);
    }
#ifdef __linux__
    const TempFolder folder("kataglyphis-text-engine-path");
    const auto latin = folder.path() / "mod\xE8le";
    std::filesystem::copy(model_dir, latin);
    text::TextGenerator elsewhere;
    recorder.record_load("differs: a model path that is no UTF-8", elsewhere.initialize(latin), elsewhere);
#endif
}

auto known_differences() -> std::vector<Difference>
{
    using enum text::TextGenError;
    const auto invalid = refused(InvalidOptions);
    const std::vector<int> thinking{
        34, 60, 116, 104, 105, 110, 107, 62, 97, 60, 47, 116, 104, 105, 110, 107, 62, 98, 34, 256
    };
    const std::vector<int> thought{ 34, 97, 60, 47, 116, 104, 105, 110, 107, 62, 98, 34, 256 };
    constexpr auto kStop = text::FinishReason::Stop;
    const nlohmann::json loaded{ { "error", "" }, { "last_error", "" }, { "initialized", true } };
    return {
        { "differs: a negative top_k in a greedy call",
          answered({ .pieces = { "d", "e", "f", "g" }, .text = "defg", .tokens = { 100, 101, 102, 103 } }),
          invalid },
        { "differs: an encoded surrogate", answered({ .tokens = { 190 }, .prompt_tokens = 9 }), invalid },
        { "differs: an overlong slash of three bytes", answered({ .tokens = { 190 }, .prompt_tokens = 9 }), invalid },
        { "differs: a tool message",
          answered({ .pieces = { "e", "f" }, .text = "ef", .tokens = { 101, 102 }, .prompt_tokens = 4 }),
          invalid },
        { "differs: a thinking block",
          answered({ .pieces = { "\"",
                       "<",
                       "t",
                       "h",
                       "i",
                       "n",
                       "k",
                       ">",
                       "a",
                       "<",
                       "/",
                       "t",
                       "h",
                       "i",
                       "n",
                       "k",
                       ">",
                       "b",
                       "\"" },
            .text = R"("<think>a</think>b")",
            .tokens = thinking,
            .finish = kStop }),
          answered({ .pieces = { "\"", "b", "\"" }, .text = R"("b")", .tokens = thinking, .finish = kStop }) },
        { "differs: the end of a thinking block alone",
          answered({ .pieces = { "\"", "a", "<", "/", "t", "h", "i", "n", "k", ">", "b", "\"" },
            .text = R"("a</think>b")",
            .tokens = thought,
            .finish = kStop }),
          // The pieces were out before the tag came; only the whole answer drops what stood before it.
          answered({ .pieces = { "\"", "a", "b", "\"" }, .text = "b\"", .tokens = thought, .finish = kStop }) },
        { "differs: a schema nested 200 deep",
          refused(GenerationFailed, "generator: Error creating grammar: recursion limit exceeded at line 1 column 136"),
          invalid },
        { "differs: a refused provider after a failed load",
          unloaded(ProviderUnavailable, "some words"),
          unloaded(ProviderUnavailable, "") },
        { "differs: MIGraphX without its plugin",
          unloaded(ProviderUnavailable, ""),
          unloaded(ProviderUnavailable, "some words") },
        { "differs: CUDA without its plugin and without the model",
          unloaded(ModelLoadFailed, "some words"),
          unloaded(ProviderUnavailable, "some words") },
        { "differs: a model path that is no UTF-8", loaded, unloaded(ModelLoadFailed, "") },
    };
}

auto transcript_of_this_process() -> Transcript
{
    const auto model_dir = kataglyphis::test::tiny_genai_model_dir();
    Recorder recorder(model_dir);
    ask_fixture_cases(recorder, model_dir);
    ask_stop_strings(recorder);
    ask_sampled(recorder);
    ask_turns(recorder);
    ask_text(recorder);
    ask_loads(recorder, model_dir);
    ask_differences(recorder, model_dir);
    ask_contract_cases(recorder.transcript);
    return std::move(recorder.transcript);
}

struct ChildRun
{
    bool passed{};
    std::string output;
    Transcript transcript;
};

// This suite again with another engine; its output goes to a file, since a runner counts the result lines of ours.
auto run_child(const std::string &engine, const std::string &filter) -> ChildRun
{
    const TempFolder folder("kataglyphis-text-engine");
    const auto output = folder.path() / "output.txt";
    const auto transcript = folder.path() / "transcript.json";
    const ScopedVariable chosen(kEngine, engine);
    const ScopedVariable wanted(kTranscriptPath, transcript.string());
    std::string command = "\"" + kataglyphis::test::executable_path().string() + "\" \"--gtest_filter=" + filter
                          + "\" > \"" + output.string() + "\" 2>&1";
#ifdef _WIN32
    // cmd /c drops the outermost pair of quotes.
    command = "\"" + command + "\"";
#endif
    ChildRun run;
    run.passed = std::system(command.c_str()) == 0;
    run.output = file_text(output);
    const auto written = nlohmann::json::parse(file_text(transcript), nullptr, false);
    if (written.is_object()) { run.transcript = written.get<Transcript>(); }
    return run;
}

auto transcript_of(const std::string &engine) -> ChildRun
{ return run_child(engine, "TextEngines.ThisProcessAnswersEveryRequest"); }

}// namespace

TEST(TextEngines, ThisProcessAnswersEveryRequest)
{
    const auto transcript = transcript_of_this_process();
    EXPECT_GE(transcript.size(), 40U);
    const auto path = antfrastructure::environment::variable(kTranscriptPath);
    if (path) { EXPECT_TRUE(kataglyphis::test::write_file(*path, nlohmann::json(transcript).dump())); }
}

TEST(TextEngines, BothGiveTheSameAnswersButForTheKnownDifferences)
{
    const auto cpp = transcript_of("cpp");
    const auto oxidant = transcript_of("oxidant");
    ASSERT_TRUE(cpp.passed) << cpp.output;
    ASSERT_TRUE(oxidant.passed) << oxidant.output;
    ASSERT_GE(cpp.transcript.size(), 40U);
    ASSERT_EQ(cpp.transcript.size(), oxidant.transcript.size());
    std::map<std::string, Difference> known;
    for (auto &row : known_differences()) { known.emplace(row.name, row); }
    for (const auto &[name, answer] : cpp.transcript) {
        ASSERT_TRUE(oxidant.transcript.contains(name)) << name;
        const auto &other = oxidant.transcript.at(name);
        const auto row = known.find(name);
        EXPECT_EQ(answer, row == known.end() ? other : row->second.cpp) << name << ", the C++ engine";
        EXPECT_EQ(other, row == known.end() ? answer : row->second.oxidant) << name << ", OxidANT's engine";
    }
    for (const auto &[name, row] : known) { EXPECT_NE(row.cpp, row.oxidant) << name; }
}

// A thinking block tells the engines apart.
TEST(TextEngines, TheVariableChoosesTheEngineAndAnythingElseIsTheCppOne)
{
    const auto engine_of = [](const std::string &value) {
        const auto run = transcript_of(value);
        const auto answer = run.transcript.find("differs: a thinking block");
        if (answer == run.transcript.end()) { return "no answer: " + run.output; }
        return answer->second.at("text").get<std::string>().contains("think") ? std::string("cpp")
                                                                              : std::string("oxidant");
    };
    EXPECT_EQ(engine_of("oxidant"), "oxidant");
    EXPECT_EQ(engine_of(""), "cpp");
    EXPECT_EQ(engine_of("cpp"), "cpp");
    EXPECT_EQ(engine_of("OxidANT"), "cpp");
    EXPECT_NE(transcript_of("OxidANT").output.find("neither cpp nor oxidant: OxidANT"), std::string::npos);
}

// The engine's other text tests again; the route test is left out, since MIGraphX has one there.
TEST(TextEngines, TheTextTestsPassOnOxidant)
{
    const auto run = run_child("oxidant", "TextGeneration*:CTextApi.*:TextContract.*:-*HasNoRouteTo*");
    EXPECT_TRUE(run.passed) << run.output;
    EXPECT_NE(run.output.find("OK ] TextGeneration.GreedyDecodingYieldsTheFixtureContinuation"), std::string::npos);
    EXPECT_NE(run.output.find("OK ] CTextApi.GeneratesThroughTheCallbackAndReportsStats"), std::string::npos);
}
