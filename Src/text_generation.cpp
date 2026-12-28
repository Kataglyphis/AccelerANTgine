module;

#include "file_read.hpp"
#include "kataglyphis_export.h"
#include "utf8_path.hpp"
#include <ort_genai_c.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

module kataglyphis.text_generation;

import kataglyphis.log;
import kataglyphis.onnx_inference;
import kataglyphis.oxidant_text_engine;
import nlohmann.json;

namespace kataglyphis::text {

namespace {

    using Clock = std::chrono::steady_clock;

    struct GenaiApi
    {
        decltype(&OgaResultGetError) ResultGetError;
        decltype(&OgaDestroyResult) DestroyResult;
        decltype(&OgaCreateConfig) CreateConfig;
        decltype(&OgaConfigClearProviders) ConfigClearProviders;
        decltype(&OgaConfigAppendProvider) ConfigAppendProvider;
        // Optional: a GenAI without it keeps its own thread default.
        decltype(&OgaConfigOverlay) ConfigOverlay = nullptr;
        decltype(&OgaDestroyConfig) DestroyConfig;
        decltype(&OgaCreateModelFromConfig) CreateModelFromConfig;
        decltype(&OgaDestroyModel) DestroyModel;
        decltype(&OgaCreateTokenizer) CreateTokenizer;
        decltype(&OgaDestroyTokenizer) DestroyTokenizer;
        decltype(&OgaTokenizerGetEosTokenIds) TokenizerGetEosTokenIds;
        decltype(&OgaTokenizerApplyChatTemplate) TokenizerApplyChatTemplate;
        decltype(&OgaDestroyString) DestroyString;
        decltype(&OgaCreateSequences) CreateSequences;
        decltype(&OgaDestroySequences) DestroySequences;
        decltype(&OgaTokenizerEncode) TokenizerEncode;
        decltype(&OgaSequencesGetSequenceCount) SequencesGetSequenceCount;
        decltype(&OgaSequencesGetSequenceData) SequencesGetSequenceData;
        decltype(&OgaCreateTokenizerStream) CreateTokenizerStream;
        decltype(&OgaDestroyTokenizerStream) DestroyTokenizerStream;
        decltype(&OgaTokenizerStreamDecode) TokenizerStreamDecode;
        decltype(&OgaCreateGeneratorParams) CreateGeneratorParams;
        decltype(&OgaDestroyGeneratorParams) DestroyGeneratorParams;
        decltype(&OgaGeneratorParamsSetSearchNumber) GeneratorParamsSetSearchNumber;
        decltype(&OgaGeneratorParamsSetSearchBool) GeneratorParamsSetSearchBool;
        decltype(&OgaGeneratorParamsSetGuidance) GeneratorParamsSetGuidance;
        decltype(&OgaCreateGenerator) CreateGenerator;
        decltype(&OgaDestroyGenerator) DestroyGenerator;
        decltype(&OgaGenerator_AppendTokenSequences) GeneratorAppendTokenSequences;
        decltype(&OgaGenerator_IsDone) GeneratorIsDone;
        decltype(&OgaGenerator_GenerateNextToken) GeneratorGenerateNextToken;
        decltype(&OgaGenerator_GetNextTokens) GeneratorGetNextTokens;
        decltype(&OgaGenerator_AppendTokens) GeneratorAppendTokens;
        decltype(&OgaGenerator_RewindTo) GeneratorRewindTo;
        decltype(&OgaGenerator_GetSequenceCount) GeneratorGetSequenceCount;
        decltype(&OgaGenerator_GetSequenceData) GeneratorGetSequenceData;
    };

#ifdef _WIN32
    constexpr const char *kDefaultLibrary = "onnxruntime-genai.dll";
    auto open_library(const char *name) -> void * { return static_cast<void *>(LoadLibraryA(name)); }
    auto library_symbol(void *library, const char *name) -> void *
    { return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(library), name)); }
#else
    constexpr const char *kDefaultLibrary = "libonnxruntime-genai.so";
    auto open_library(const char *name) -> void * { return dlopen(name, RTLD_NOW | RTLD_LOCAL); }
    auto library_symbol(void *library, const char *name) -> void * { return dlsym(library, name); }
#endif

    template<typename Fn> auto bind(void *library, const char *name, Fn &slot) -> bool
    {
        slot = reinterpret_cast<Fn>(library_symbol(library, name));
        if (slot == nullptr) { log::error("ONNX Runtime GenAI: {} is missing from the loaded library", name); }
        return slot != nullptr;
    }

    // The loader's search, as for the chain ORT: ld.so.conf on Linux, the image's PATH on Windows.
    auto load_api() -> const GenaiApi *
    {
        static const std::unique_ptr<GenaiApi> api = [] -> std::unique_ptr<GenaiApi> {
            void *library = open_library(kDefaultLibrary);
            if (library == nullptr) {
                log::error("ONNX Runtime GenAI: cannot load {}", kDefaultLibrary);
                return nullptr;
            }
            auto table = std::make_unique<GenaiApi>();
            const bool complete =
              bind(library, "OgaResultGetError", table->ResultGetError)
              && bind(library, "OgaDestroyResult", table->DestroyResult)
              && bind(library, "OgaCreateConfig", table->CreateConfig)
              && bind(library, "OgaConfigClearProviders", table->ConfigClearProviders)
              && bind(library, "OgaConfigAppendProvider", table->ConfigAppendProvider)
              && bind(library, "OgaDestroyConfig", table->DestroyConfig)
              && bind(library, "OgaCreateModelFromConfig", table->CreateModelFromConfig)
              && bind(library, "OgaDestroyModel", table->DestroyModel)
              && bind(library, "OgaCreateTokenizer", table->CreateTokenizer)
              && bind(library, "OgaDestroyTokenizer", table->DestroyTokenizer)
              && bind(library, "OgaTokenizerGetEosTokenIds", table->TokenizerGetEosTokenIds)
              && bind(library, "OgaTokenizerApplyChatTemplate", table->TokenizerApplyChatTemplate)
              && bind(library, "OgaDestroyString", table->DestroyString)
              && bind(library, "OgaCreateSequences", table->CreateSequences)
              && bind(library, "OgaDestroySequences", table->DestroySequences)
              && bind(library, "OgaTokenizerEncode", table->TokenizerEncode)
              && bind(library, "OgaSequencesGetSequenceCount", table->SequencesGetSequenceCount)
              && bind(library, "OgaSequencesGetSequenceData", table->SequencesGetSequenceData)
              && bind(library, "OgaCreateTokenizerStream", table->CreateTokenizerStream)
              && bind(library, "OgaDestroyTokenizerStream", table->DestroyTokenizerStream)
              && bind(library, "OgaTokenizerStreamDecode", table->TokenizerStreamDecode)
              && bind(library, "OgaCreateGeneratorParams", table->CreateGeneratorParams)
              && bind(library, "OgaDestroyGeneratorParams", table->DestroyGeneratorParams)
              && bind(library, "OgaGeneratorParamsSetSearchNumber", table->GeneratorParamsSetSearchNumber)
              && bind(library, "OgaGeneratorParamsSetSearchBool", table->GeneratorParamsSetSearchBool)
              && bind(library, "OgaGeneratorParamsSetGuidance", table->GeneratorParamsSetGuidance)
              && bind(library, "OgaCreateGenerator", table->CreateGenerator)
              && bind(library, "OgaDestroyGenerator", table->DestroyGenerator)
              && bind(library, "OgaGenerator_AppendTokenSequences", table->GeneratorAppendTokenSequences)
              && bind(library, "OgaGenerator_IsDone", table->GeneratorIsDone)
              && bind(library, "OgaGenerator_GenerateNextToken", table->GeneratorGenerateNextToken)
              && bind(library, "OgaGenerator_GetNextTokens", table->GeneratorGetNextTokens)
              && bind(library, "OgaGenerator_AppendTokens", table->GeneratorAppendTokens)
              && bind(library, "OgaGenerator_RewindTo", table->GeneratorRewindTo)
              && bind(library, "OgaGenerator_GetSequenceCount", table->GeneratorGetSequenceCount)
              && bind(library, "OgaGenerator_GetSequenceData", table->GeneratorGetSequenceData);
            table->ConfigOverlay =
              reinterpret_cast<decltype(&OgaConfigOverlay)>(library_symbol(library, "OgaConfigOverlay"));
            return complete ? std::move(table) : nullptr;
        }();
        return api.get();
    }

    // GenAI's words for this thread's last failed call; a generator copies them out under its lock.
    auto last_genai_failure() -> std::string &
    {
        thread_local std::string message;
        return message;
    }

    auto failure(const GenaiApi &api, OgaResult *result, std::string_view what) -> std::optional<std::string>
    {
        if (result == nullptr) { return std::nullopt; }
        std::string message = api.ResultGetError(result);
        log::error("ONNX Runtime GenAI: {}: {}", what, message);
        last_genai_failure() = std::string(what) + ": " + message;
        api.DestroyResult(result);
        return message;
    }

    auto succeeded(const GenaiApi &api, OgaResult *result, std::string_view what) -> bool
    { return !failure(api, result, what); }

    // GenAI built without llguidance refuses a schema with this text; any other refusal is the generator's, as in Rust.
    auto guidance_error(std::string_view message) -> TextGenError
    {
        return message.contains("Guidance is unavailable") ? TextGenError::JsonSchemaUnsupported
                                                           : TextGenError::GenerationFailed;
    }

    // The end of the longest stop-string prefix the text ends with: text that may still become a stop string.
    auto held_back(std::string_view text, const std::vector<std::string> &stop) -> std::size_t
    {
        std::size_t longest = 0;
        for (const auto &candidate : stop) {
            for (std::size_t length = std::min(candidate.size() - 1, text.size()); length > longest; --length) {
                if (text.ends_with(std::string_view(candidate).substr(0, length))) {
                    longest = length;
                    break;
                }
            }
        }
        return longest;
    }

    // The earliest stop string that ends after `from`, as an offset into text.
    auto stop_position(std::string_view text, const std::vector<std::string> &stop, std::size_t from) -> std::size_t
    {
        std::size_t first = std::string_view::npos;
        for (const auto &candidate : stop) {
            const std::size_t start = from > candidate.size() ? from - candidate.size() : 0;
            first = std::min(first, text.find(candidate, start));
        }
        return first;
    }

    void emit(const std::string &text, std::size_t &emitted, std::size_t until, const TextCallback &on_text)
    {
        if (until <= emitted) { return; }
        if (on_text) { on_text(std::string_view(text).substr(emitted, until - emitted)); }
        emitted = until;
    }

    // UTF-8 without a NUL: GenAI reads every text as a C string, and the JSON writer has no error to return for a broken sequence.
    auto is_plain_utf8(std::string_view text) -> bool
    {
        std::size_t continuation = 0;
        for (const char raw : text) {
            const auto byte = static_cast<unsigned char>(raw);
            if (byte == 0) { return false; }
            if (continuation > 0) {
                if ((byte & 0xC0U) != 0x80U) { return false; }
                --continuation;
            } else if (byte >= 0x80U) {
                if (byte >= 0xC2U && byte <= 0xDFU) {
                    continuation = 1;
                } else if ((byte & 0xF0U) == 0xE0U) {
                    continuation = 2;
                } else if (byte >= 0xF0U && byte <= 0xF4U) {
                    continuation = 3;
                } else {
                    return false;
                }
            }
        }
        return continuation == 0;
    }

    // A schema is a JSON object; anything else is the caller's mistake, refused before the engine sees it.
    auto is_json_object(const std::string &text) -> bool
    { return nlohmann::json::parse(text, nullptr, false).is_object(); }

    auto valid_options(const GenerationOptions &options) -> bool
    {
        return options.max_new_tokens > 0 && (!options.seed || *options.seed >= 0) && std::isfinite(options.temperature)
               && std::isfinite(options.top_p) && (options.json_schema.empty() || is_json_object(options.json_schema))
               && std::ranges::none_of(
                 options.stop, [](const std::string &stop) { return stop.empty() || !is_plain_utf8(stop); });
    }

    // The roles every binding's chat template knows (ANTfrastructure CON288 (c)); GenAI would pass another one on.
    constexpr std::array<std::string_view, 4> kRoles{ "system", "user", "assistant", "tool" };

    auto valid_messages(const std::vector<ChatMessage> &messages) -> bool
    {
        return !messages.empty() && std::ranges::all_of(messages, [](const ChatMessage &message) {
            return is_plain_utf8(message.role) && is_plain_utf8(message.content)
                   && std::ranges::find(kRoles, message.role) != kRoles.end();
        });
    }

    template<typename T, auto Destroy> struct Release
    {
        const GenaiApi *api = nullptr;
        void operator()(T *handle) const
        {
            if (handle != nullptr) { (api->*Destroy)(handle); }
        }
    };

    using Config = std::unique_ptr<OgaConfig, Release<OgaConfig, &GenaiApi::DestroyConfig>>;
    using Model = std::unique_ptr<OgaModel, Release<OgaModel, &GenaiApi::DestroyModel>>;
    using Tokenizer = std::unique_ptr<OgaTokenizer, Release<OgaTokenizer, &GenaiApi::DestroyTokenizer>>;
    using Sequences = std::unique_ptr<OgaSequences, Release<OgaSequences, &GenaiApi::DestroySequences>>;
    using Stream = std::unique_ptr<OgaTokenizerStream, Release<OgaTokenizerStream, &GenaiApi::DestroyTokenizerStream>>;
    using Params = std::unique_ptr<OgaGeneratorParams, Release<OgaGeneratorParams, &GenaiApi::DestroyGeneratorParams>>;
    using Generator = std::unique_ptr<OgaGenerator, Release<OgaGenerator, &GenaiApi::DestroyGenerator>>;

    // GenAI's provider name, nullptr for CPU; a provider GenAI has no route to is ProviderUnavailable.
    auto provider_name(ExecutionProvider provider) -> std::expected<const char *, TextGenError>
    {
        switch (provider) {
        case ExecutionProvider::Cuda:
            return "cuda";
        case ExecutionProvider::DirectML:
            return "dml";
        case ExecutionProvider::Cpu:
            return nullptr;
        case ExecutionProvider::MigraphX:
        case ExecutionProvider::Xnnpack:
        case ExecutionProvider::Dnnl:
            break;
        }
        return std::unexpected(TextGenError::ProviderUnavailable);
    }

    auto messages_json(const std::vector<ChatMessage> &messages) -> std::string
    {
        auto array = nlohmann::json::array();
        for (const auto &message : messages) {
            array.push_back({ { "role", message.role }, { "content", message.content } });
        }
        // Replace, not strict: built without exceptions a sequence the check above let through would abort the process.
        return array.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    }

    // Room a greedy generator keeps for the turns after this one; its KV buffer is as long (45 KB a token for SmolLM2-135M).
    constexpr std::size_t kTurnHeadroom = 1024;

    // Sampling and guidance carry state a continued generator would not reset, so only a greedy turn continues one.
    auto continues(const GenerationOptions &options) -> bool
    { return !(options.temperature > 0.0) && options.json_schema.empty(); }

    // genai_config.json's model.context_length, or 0: then a greedy generator is not capped by it.
    auto context_length(const std::filesystem::path &model_dir) -> std::size_t
    {
        const auto text = antfrastructure::file_read::read_text(model_dir / "genai_config.json");
        const auto config = nlohmann::json::parse(text.value_or(std::string{}), nullptr, false);
        if (config.is_discarded()) { return 0; }
        const auto length = config.value(nlohmann::json::json_pointer("/model/context_length"), std::int64_t{ 0 });
        return length > 0 ? static_cast<std::size_t>(length) : 0;
    }

    auto milliseconds(Clock::duration duration) -> double
    { return std::chrono::duration<double, std::milli>(duration).count(); }

}// namespace

struct TextGenerator::Impl
{
    // Null unless KATAGLYPHIS_TEXT_ENGINE chose OxidANT, whose engine then answers every call instead of the rest here.
    std::unique_ptr<OxidantTextEngine> oxidant = make_oxidant_text_engine();
    const GenaiApi *api = nullptr;
    Model model;
    Tokenizer tokenizer;
    // What the loaded model says about itself, and the greedy generator it keeps between turns.
    struct State
    {
        std::vector<std::int32_t> eos_tokens;
        // genai_config.json's context_length, 0 when it names none.
        std::size_t context_tokens = 0;
        // The last greedy generator, every token it holds and its room: a turn that extends them appends only the rest.
        Generator live;
        std::vector<std::int32_t> live_ids;
        std::size_t live_room = 0;
        // Why the last initialize or generate failed, in GenAI's words; empty after a success or a refusal of our own.
        std::string failure;
    } state;
    mutable std::shared_mutex mutex;
    std::atomic<bool> cancel{ false };
    // Read without the mutex: a caller asking during a generation, from its own callback even, must not wait for it.
    std::atomic<bool> ready{ false };

    auto load(const std::filesystem::path &model_dir, ExecutionProvider provider, const char *name)
      -> std::expected<void, TextGenError>;
    auto run(const std::vector<ChatMessage> &messages, const GenerationOptions &options, const TextCallback &on_text)
      -> std::expected<GenerationResult, TextGenError>;
    auto prompt_tokens(const std::vector<ChatMessage> &messages) const -> std::expected<Sequences, TextGenError>;
    auto make_generator(const OgaSequences &prompt, std::size_t max_length, const GenerationOptions &options) const
      -> std::expected<Generator, TextGenError>;
    auto configure(OgaGeneratorParams *params, std::size_t max_length, const GenerationOptions &options) const -> bool;
    auto continue_live(std::span<const std::int32_t> ids, std::size_t needed) -> OgaGenerator *;
    auto greedy_generator(const OgaSequences &prompt,
      std::span<const std::int32_t> ids,
      const GenerationOptions &options) -> std::expected<OgaGenerator *, TextGenError>;
    void remember(OgaGenerator *generator);
    auto next_token(OgaGenerator *generator, OgaTokenizerStream *stream, GenerationResult &result) const
      -> std::expected<void, TextGenError>;
    auto decode(OgaGenerator *generator,
      const GenerationOptions &options,
      const TextCallback &on_text,
      GenerationResult &result,
      Clock::time_point start) const -> std::expected<void, TextGenError>;
    void finish(GenerationResult &result,
      bool stopped,
      Clock::time_point start,
      Clock::time_point first,
      Clock::time_point end) const;
};

auto TextGenerator::Impl::prompt_tokens(const std::vector<ChatMessage> &messages) const
  -> std::expected<Sequences, TextGenError>
{
    const std::string chat = messages_json(messages);
    const char *prompt = nullptr;
    if (!succeeded(*api,
          api->TokenizerApplyChatTemplate(tokenizer.get(), nullptr, chat.c_str(), nullptr, true, &prompt),
          "chat template")) {
        return std::unexpected(TextGenError::ChatTemplateFailed);
    }
    const std::string text = prompt;
    api->DestroyString(prompt);
    OgaSequences *raw = nullptr;
    if (!succeeded(*api, api->CreateSequences(&raw), "sequences")) {
        return std::unexpected(TextGenError::EncodeFailed);
    }
    Sequences sequences{ raw, { api } };
    if (!succeeded(*api, api->TokenizerEncode(tokenizer.get(), text.c_str(), sequences.get()), "encode")) {
        return std::unexpected(TextGenError::EncodeFailed);
    }
    return sequences;
}

auto TextGenerator::Impl::make_generator(const OgaSequences &prompt,
  std::size_t max_length,
  const GenerationOptions &options) const -> std::expected<Generator, TextGenError>
{
    OgaGeneratorParams *raw_params = nullptr;
    if (!succeeded(*api, api->CreateGeneratorParams(model.get(), &raw_params), "generator params")) {
        return std::unexpected(TextGenError::GenerationFailed);
    }
    const Params params{ raw_params, { api } };
    if (!configure(params.get(), max_length, options)) { return std::unexpected(TextGenError::InvalidOptions); }
    OgaGenerator *raw_generator = nullptr;
    if (const auto error =
          failure(*api, api->CreateGenerator(model.get(), params.get(), &raw_generator), "generator")) {
        return std::unexpected(options.json_schema.empty() ? TextGenError::GenerationFailed : guidance_error(*error));
    }
    Generator generator{ raw_generator, { api } };
    if (!succeeded(*api, api->GeneratorAppendTokenSequences(generator.get(), &prompt), "prompt")) {
        return std::unexpected(TextGenError::GenerationFailed);
    }
    return generator;
}

auto TextGenerator::Impl::continue_live(std::span<const std::int32_t> ids, std::size_t needed) -> OgaGenerator *
{
    if (state.live == nullptr || ids.empty() || needed > state.live_room) { return nullptr; }
    // The last prompt token goes in again at least: the generator needs a new token to give its next logits.
    const auto held = std::ranges::mismatch(state.live_ids, ids.first(ids.size() - 1)).in1;
    const auto common = static_cast<std::size_t>(std::distance(state.live_ids.begin(), held));
    const auto rest = ids.subspan(common);
    if (common == 0
        || (common < state.live_ids.size()
            && !succeeded(*api, api->GeneratorRewindTo(state.live.get(), common), "rewind"))
        || !succeeded(*api, api->GeneratorAppendTokens(state.live.get(), rest.data(), rest.size()), "append")) {
        state.live.reset();
        return nullptr;
    }
    return state.live.get();
}

auto TextGenerator::Impl::greedy_generator(const OgaSequences &prompt,
  std::span<const std::int32_t> ids,
  const GenerationOptions &options) -> std::expected<OgaGenerator *, TextGenError>
{
    const std::size_t needed = ids.size() + static_cast<std::size_t>(options.max_new_tokens);
    if (OgaGenerator *continued = continue_live(ids, needed); continued != nullptr) { return continued; }
    std::size_t room = needed + kTurnHeadroom;
    if (state.context_tokens > 0) { room = std::min(room, std::max(state.context_tokens, needed)); }
    auto made = make_generator(prompt, room, options);
    if (!made) { return std::unexpected(made.error()); }
    state.live = std::move(*made);
    state.live_room = room;
    return state.live.get();
}

void TextGenerator::Impl::remember(OgaGenerator *generator)
{
    const std::int32_t *data = api->GeneratorGetSequenceData(generator, 0);
    if (data == nullptr) {
        state.live.reset();
        return;
    }
    const std::span<const std::int32_t> held(data, api->GeneratorGetSequenceCount(generator, 0));
    state.live_ids.assign(held.begin(), held.end());
}

auto TextGenerator::Impl::configure(OgaGeneratorParams *params,
  std::size_t max_length,
  const GenerationOptions &options) const -> bool
{
    const bool sample = options.temperature > 0.0;
    bool configured =
      succeeded(
        *api, api->GeneratorParamsSetSearchNumber(params, "max_length", static_cast<double>(max_length)), "max_length")
      && succeeded(*api, api->GeneratorParamsSetSearchBool(params, "do_sample", sample), "do_sample");
    if (configured && sample) {
        configured =
          succeeded(
            *api, api->GeneratorParamsSetSearchNumber(params, "temperature", options.temperature), "temperature")
          && succeeded(*api, api->GeneratorParamsSetSearchNumber(params, "top_p", options.top_p), "top_p")
          && succeeded(*api, api->GeneratorParamsSetSearchNumber(params, "top_k", options.top_k), "top_k");
    }
    if (configured && options.seed) {
        configured =
          succeeded(*api, api->GeneratorParamsSetSearchNumber(params, "random_seed", *options.seed), "random_seed");
    }
    if (configured && !options.json_schema.empty()) {
        configured = succeeded(
          *api, api->GeneratorParamsSetGuidance(params, "json_schema", options.json_schema.c_str(), false), "guidance");
    }
    return configured;
}

auto TextGenerator::Impl::next_token(OgaGenerator *generator,
  OgaTokenizerStream *stream,
  GenerationResult &result) const -> std::expected<void, TextGenError>
{
    const std::int32_t *next = nullptr;
    std::size_t count = 0;
    if (!succeeded(*api, api->GeneratorGenerateNextToken(generator), "next token")
        || !succeeded(*api, api->GeneratorGetNextTokens(generator, &next, &count), "next tokens") || count == 0) {
        return std::unexpected(TextGenError::GenerationFailed);
    }
    result.tokens.push_back(*next);
    const char *piece = nullptr;
    if (!succeeded(*api, api->TokenizerStreamDecode(stream, *next, &piece), "decode")) {
        return std::unexpected(TextGenError::TokenizerFailed);
    }
    // A piece that ends inside a UTF-8 character stays in the stream until it is complete.
    if (piece != nullptr) { result.text += piece; }
    return {};
}

auto TextGenerator::Impl::decode(OgaGenerator *generator,
  const GenerationOptions &options,
  const TextCallback &on_text,
  GenerationResult &result,
  Clock::time_point start) const -> std::expected<void, TextGenError>
{
    OgaTokenizerStream *raw_stream = nullptr;
    if (!succeeded(*api, api->CreateTokenizerStream(tokenizer.get(), &raw_stream), "tokenizer stream")) {
        return std::unexpected(TextGenError::TokenizerFailed);
    }
    const Stream stream{ raw_stream, { api } };
    auto first = start;
    std::size_t emitted = 0;
    bool stopped = false;
    const auto budget = static_cast<std::size_t>(options.max_new_tokens);
    // A greedy generator has room past this turn's budget, so the budget ends the turn, not only the generator.
    while (!stopped && result.tokens.size() < budget && !api->GeneratorIsDone(generator)) {
        if (cancel.load()) {
            result.finish_reason = FinishReason::Cancelled;
            break;
        }
        const std::size_t before = result.text.size();
        if (auto stepped = next_token(generator, stream.get(), result); !stepped) { return stepped; }
        if (result.tokens.size() == 1) { first = Clock::now(); }
        if (const auto at = stop_position(result.text, options.stop, before); at != std::string::npos) {
            result.text.resize(at);
            stopped = true;
        }
        emit(result.text, emitted, result.text.size() - (stopped ? 0 : held_back(result.text, options.stop)), on_text);
    }
    emit(result.text, emitted, result.text.size(), on_text);
    finish(result, stopped, start, first, Clock::now());
    return {};
}

void TextGenerator::Impl::finish(GenerationResult &result,
  bool stopped,
  Clock::time_point start,
  Clock::time_point first,
  Clock::time_point end) const
{
    if (result.finish_reason != FinishReason::Cancelled) {
        const bool ended =
          stopped || (!result.tokens.empty() && std::ranges::contains(state.eos_tokens, result.tokens.back()));
        result.finish_reason = ended ? FinishReason::Stop : FinishReason::Length;
    }
    if (!result.tokens.empty()) { result.time_to_first_token_ms = milliseconds(first - start); }
    if (result.tokens.size() > 1 && end > first) {
        result.decode_tokens_per_second =
          static_cast<double>(result.tokens.size() - 1) / std::chrono::duration<double>(end - first).count();
    }
}

TextGenerator::TextGenerator() : impl_(std::make_unique<Impl>()) {}
TextGenerator::~TextGenerator() = default;
TextGenerator::TextGenerator(TextGenerator &&) noexcept = default;
auto TextGenerator::operator=(TextGenerator &&) noexcept -> TextGenerator & = default;

auto TextGenerator::initialize(const std::filesystem::path &model_dir, ExecutionProvider provider)
  -> std::expected<void, TextGenError>
{
    if (impl_->oxidant) { return impl_->oxidant->initialize(model_dir, provider); }
    const auto name = provider_name(provider);
    if (!name) { return std::unexpected(name.error()); }
    const std::unique_lock lock(impl_->mutex);
    last_genai_failure().clear();
    auto loaded = impl_->load(model_dir, provider, *name);
    impl_->state.failure = loaded ? std::string{} : std::exchange(last_genai_failure(), {});
    return loaded;
}

KATAGLYPHIS_CPP_API auto text_intra_op_threads(const std::filesystem::path &model_dir) -> std::optional<int>
{
    const auto text = antfrastructure::file_read::read_text(model_dir / "genai_config.json");
    const auto config = nlohmann::json::parse(text.value_or(std::string{}), nullptr, false);
    // Decoding is memory-bound: on a Pi 5 one thread answered fastest and slowed a detector beside it least (hub CON218).
    const nlohmann::json::json_pointer set_by_model("/model/decoder/session_options/intra_op_num_threads");
    if (!config.is_discarded() && config.value(set_by_model, std::int64_t{ -1 }) >= 0) { return std::nullopt; }
    constexpr int kMaxTextThreads = 4;
    return std::clamp(inference::shipped_ort_threads() / 2, 1, kMaxTextThreads);
}

auto TextGenerator::Impl::load(const std::filesystem::path &model_dir, ExecutionProvider provider, const char *name)
  -> std::expected<void, TextGenError>
{
    const GenaiApi *genai = load_api();
    if (genai == nullptr) { return std::unexpected(TextGenError::LibraryUnavailable); }
    OgaConfig *raw_config = nullptr;
    // GenAI reads the path as UTF-8; string() is the ANSI code page on Windows, which a user folder like "Jörg" breaks.
    const std::string utf8_dir = antfrastructure::utf8_paths::utf8_text(model_dir);
    if (!succeeded(*genai, genai->CreateConfig(utf8_dir.c_str(), &raw_config), "config")) {
        return std::unexpected(TextGenError::ModelLoadFailed);
    }
    const Config config{ raw_config, { genai } };
    // GenAI's "cuda" takes ONNX Runtime's registered plugin; unregistered, it asks the module for an entry it lacks.
    if (auto registered = inference::register_plugin(provider); !registered) {
        log::error("ONNX Runtime GenAI: {}", registered.error());
        last_genai_failure() = std::move(registered.error());
        return std::unexpected(TextGenError::ProviderUnavailable);
    }
    if (!succeeded(*genai, genai->ConfigClearProviders(config.get()), "providers")
        || (name != nullptr && !succeeded(*genai, genai->ConfigAppendProvider(config.get(), name), name))) {
        return std::unexpected(TextGenError::ProviderUnavailable);
    }
    if (const auto threads = text_intra_op_threads(model_dir); threads && genai->ConfigOverlay != nullptr) {
        // Plain text: gcc x64 crashed building the nested initializer-list json in this module (ff3aef3's stack).
        const auto overlay =
          std::format(R"({{"model":{{"decoder":{{"session_options":{{"intra_op_num_threads":{}}}}}}}}})", *threads);
        if (!succeeded(*genai, genai->ConfigOverlay(config.get(), overlay.c_str()), "thread overlay")) {
            return std::unexpected(TextGenError::ModelLoadFailed);
        }
    }
    OgaModel *raw_model = nullptr;
    if (!succeeded(*genai, genai->CreateModelFromConfig(config.get(), &raw_model), "model")) {
        return std::unexpected(TextGenError::ModelLoadFailed);
    }
    Model loaded_model{ raw_model, { genai } };
    OgaTokenizer *raw_tokenizer = nullptr;
    if (!succeeded(*genai, genai->CreateTokenizer(loaded_model.get(), &raw_tokenizer), "tokenizer")) {
        return std::unexpected(TextGenError::TokenizerFailed);
    }
    Tokenizer loaded_tokenizer{ raw_tokenizer, { genai } };
    const std::int32_t *eos = nullptr;
    std::size_t eos_count = 0;
    if (!succeeded(*genai, genai->TokenizerGetEosTokenIds(loaded_tokenizer.get(), &eos, &eos_count), "eos tokens")) {
        return std::unexpected(TextGenError::TokenizerFailed);
    }
    const std::span<const std::int32_t> eos_ids(eos, eos_count);
    state.eos_tokens.assign(eos_ids.begin(), eos_ids.end());
    state.context_tokens = context_length(model_dir);
    state.live.reset();
    this->api = genai;
    this->tokenizer = std::move(loaded_tokenizer);
    this->model = std::move(loaded_model);
    ready.store(true);
    return {};
}

auto TextGenerator::is_initialized() const -> bool
{ return impl_->oxidant ? impl_->oxidant->is_initialized() : impl_->ready.load(); }

auto TextGenerator::generate(const std::vector<ChatMessage> &messages,
  const GenerationOptions &options,
  const TextCallback &on_text) -> std::expected<GenerationResult, TextGenError>
{
    if (impl_->oxidant) { return impl_->oxidant->generate(messages, options, on_text); }
    const std::unique_lock lock(impl_->mutex);
    last_genai_failure().clear();
    auto generated = impl_->run(messages, options, on_text);
    impl_->state.failure = generated ? std::string{} : std::exchange(last_genai_failure(), {});
    return generated;
}

auto TextGenerator::last_error() const -> std::string
{
    if (impl_->oxidant) { return impl_->oxidant->last_error(); }
    const std::shared_lock lock(impl_->mutex);
    return impl_->state.failure;
}

auto TextGenerator::Impl::run(const std::vector<ChatMessage> &messages,
  const GenerationOptions &options,
  const TextCallback &on_text) -> std::expected<GenerationResult, TextGenError>
{
    if (model == nullptr) { return std::unexpected(TextGenError::NotInitialized); }
    if (!valid_messages(messages) || !valid_options(options)) { return std::unexpected(TextGenError::InvalidOptions); }
    cancel.store(false);
    // The clock starts before the prompt goes in, so the first token's time includes the prefill.
    const auto start = Clock::now();
    auto prompt = prompt_tokens(messages);
    if (!prompt) { return std::unexpected(prompt.error()); }
    GenerationResult result;
    result.prompt_tokens = api->SequencesGetSequenceCount(prompt->get(), 0);
    const std::span<const std::int32_t> ids(api->SequencesGetSequenceData(prompt->get(), 0), result.prompt_tokens);
    // Refused on every path, greedy or sampled (owner D7, ANTfrastructure CON288).
    if (state.context_tokens > 0
        && ids.size() + static_cast<std::size_t>(options.max_new_tokens) > state.context_tokens) {
        return std::unexpected(TextGenError::ContextLengthExceeded);
    }
    Generator fresh;
    OgaGenerator *generator = nullptr;
    if (continues(options)) {
        auto live = greedy_generator(**prompt, ids, options);
        if (!live) { return std::unexpected(live.error()); }
        generator = *live;
    } else {
        auto made = make_generator(**prompt, ids.size() + static_cast<std::size_t>(options.max_new_tokens), options);
        if (!made) { return std::unexpected(made.error()); }
        fresh = std::move(*made);
        generator = fresh.get();
    }
    const auto decoded = decode(generator, options, on_text, result, start);
    if (generator == state.live.get()) {
        if (decoded) {
            remember(generator);
        } else {
            state.live.reset();
        }
    }
    if (!decoded) { return std::unexpected(decoded.error()); }
    return result;
}

void TextGenerator::request_cancel() noexcept
{
    if (impl_->oxidant) {
        impl_->oxidant->request_cancel();
    } else {
        impl_->cancel.store(true);
    }
}

auto to_string(TextGenError error) noexcept -> std::string_view
{
    switch (error) {
    case TextGenError::LibraryUnavailable:
        return "the ONNX Runtime GenAI library could not be loaded";
    case TextGenError::ModelLoadFailed:
        return "the model directory could not be loaded";
    case TextGenError::ProviderUnavailable:
        return "the execution provider is not available";
    case TextGenError::TokenizerFailed:
        return "the tokenizer failed";
    case TextGenError::ChatTemplateFailed:
        return "the chat template could not be applied";
    case TextGenError::EncodeFailed:
        return "the prompt could not be encoded";
    case TextGenError::InvalidOptions:
        return "the messages or options are invalid";
    case TextGenError::GenerationFailed:
        return "generation failed";
    case TextGenError::NotInitialized:
        return "the generator is not initialized";
    case TextGenError::JsonSchemaUnsupported:
        return "this ONNX Runtime GenAI build has no JSON schema support";
    case TextGenError::ContextLengthExceeded:
        return "the prompt and the budget exceed the model's context";
    }
    return "unknown error";
}

}// namespace kataglyphis::text
