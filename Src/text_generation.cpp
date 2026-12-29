module;

#include "kataglyphis_export.h"
#include "oxidant_bridge/text.h"
#include "utf8_path.hpp"

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module kataglyphis.text_generation;

import kataglyphis.log;
import kataglyphis.onnx_inference;

namespace kataglyphis::text {

namespace {

    namespace bridge = kataglyphis::oxidant::accel::text;

    auto bytes(std::string_view text) -> rust::Slice<const std::uint8_t>
    { return { reinterpret_cast<const std::uint8_t *>(text.data()), text.size() }; }

    auto view(const rust::String &text) -> std::string_view { return { text.data(), text.size() }; }

    // The bridge numbers its statuses as the C ABI does: this enum's value plus one, zero for none.
    auto error_of(bridge::Status status) -> TextGenError
    { return static_cast<TextGenError>(static_cast<int>(status) - 1); }

    // A caller's mistake, which the returned error names; the log is for what the caller cannot see.
    auto is_refusal(bridge::Status status) -> bool
    {
        return status == bridge::Status::InvalidOptions || status == bridge::Status::NotInitialized
               || status == bridge::Status::ContextLengthExceeded;
    }

    // The bridge borrows every text, so the vectors live as long as the call.
    auto start(bridge::TextGenerator &generator,
      const std::vector<ChatMessage> &messages,
      const GenerationOptions &options) -> bridge::Failure
    {
        std::vector<bridge::Message> chat;
        chat.reserve(messages.size());
        for (const auto &message : messages) { chat.push_back({ bytes(message.role), bytes(message.content) }); }
        std::vector<bridge::Stop> stop;
        stop.reserve(options.stop.size());
        for (const auto &text : options.stop) { stop.push_back({ bytes(text) }); }
        const bridge::Options bridged{
            .max_new_tokens = options.max_new_tokens,
            .temperature = options.temperature,
            .top_p = options.top_p,
            .top_k = options.top_k,
            .has_seed = options.seed.has_value(),
            .seed = options.seed.value_or(0),
            .json_schema = bytes(options.json_schema),
            .stop = { stop.data(), stop.size() },
        };
        return generator.start({ chat.data(), chat.size() }, bridged);
    }

    auto result_of(const bridge::Piece &last) -> GenerationResult
    {
        GenerationResult result;
        result.text = std::string(last.answer);
        result.tokens.assign(last.tokens.begin(), last.tokens.end());
        result.finish_reason = static_cast<FinishReason>(last.stats.finish);
        result.prompt_tokens = last.stats.prompt_tokens;
        result.time_to_first_token_ms = last.stats.time_to_first_token_ms;
        result.decode_tokens_per_second = last.stats.decode_tokens_per_second;
        return result;
    }

}// namespace

struct TextGenerator::Impl
{
    rust::Box<bridge::TextGenerator> generator = bridge::new_text_generator();
    // Held apart from the generator: a cancel must not wait for the generation that holds the lock.
    rust::Box<bridge::CancelHandle> cancel = generator->cancel_handle();
    mutable std::shared_mutex mutex;
    // Apart from the lock too: is_initialized answers from a callback, which runs inside it.
    std::atomic<bool> ready{ false };
    std::string failure;

    auto finish(const bridge::Failure &failed) -> std::expected<void, TextGenError>;
};

// Ends a call under the lock: its log records, its reason for last_error and its status.
auto TextGenerator::Impl::finish(const bridge::Failure &failed) -> std::expected<void, TextGenError>
{
    // The records wait on the thread that made the call, so every bridged call is followed by one drain.
    log::drain_oxidant();
    ready.store(generator->is_initialized());
    failure = std::string(failed.genai);
    if (failed.status == bridge::Status::Ok) { return {}; }
    // GenAI's own words are in the drained records already.
    if (failure.empty() && !is_refusal(failed.status)) { log::error("OxidANT: {}", view(failed.message)); }
    return std::unexpected(error_of(failed.status));
}

TextGenerator::TextGenerator() : impl_(std::make_unique<Impl>()) {}
TextGenerator::~TextGenerator() = default;
TextGenerator::TextGenerator(TextGenerator &&) noexcept = default;
auto TextGenerator::operator=(TextGenerator &&) noexcept -> TextGenerator & = default;

auto TextGenerator::initialize(const std::filesystem::path &model_dir, ExecutionProvider provider)
  -> std::expected<void, TextGenError>
{
    const std::unique_lock lock(impl_->mutex);
    // GenAI takes ONNX Runtime's registered plugin, and only the detector's engine registers one.
    if (auto registered = inference::register_plugin(provider); !registered) {
        log::error("ONNX Runtime GenAI: {}", registered.error());
        impl_->failure = std::move(registered.error());
        return std::unexpected(TextGenError::ProviderUnavailable);
    }
    const auto path = antfrastructure::utf8_paths::utf8_text(model_dir);
    return impl_->finish(impl_->generator->initialize(bytes(path), static_cast<bridge::Provider>(provider)));
}

auto TextGenerator::is_initialized() const -> bool { return impl_->ready.load(); }

auto TextGenerator::generate(const std::vector<ChatMessage> &messages,
  const GenerationOptions &options,
  const TextCallback &on_text) -> std::expected<GenerationResult, TextGenError>
{
    const std::unique_lock lock(impl_->mutex);
    if (auto started = impl_->finish(start(*impl_->generator, messages, options)); !started) {
        return std::unexpected(started.error());
    }
    while (true) {
        const auto piece = impl_->generator->next_piece();
        if (auto pulled = impl_->finish(piece.failure); !pulled) { return std::unexpected(pulled.error()); }
        if (on_text && !piece.text.empty()) { on_text(view(piece.text)); }
        if (piece.finished) { return result_of(piece); }
    }
}

auto TextGenerator::last_error() const -> std::string
{
    const std::shared_lock lock(impl_->mutex);
    return impl_->failure;
}

void TextGenerator::request_cancel() noexcept { impl_->cancel->cancel(); }

KATAGLYPHIS_CPP_API auto text_intra_op_threads(const std::filesystem::path &model_dir) -> std::optional<int>
{
    const auto path = antfrastructure::utf8_paths::utf8_text(model_dir);
    const int threads = bridge::text_intra_op_threads(bytes(path));
    log::drain_oxidant();
    return threads > 0 ? std::optional(threads) : std::nullopt;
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
