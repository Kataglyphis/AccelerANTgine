module;

#include "kataglyphis_export.h"
#include "linked_runtime.hpp"
#include "oxidant_bridge/session.h"
#include "utf8_path.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module kataglyphis.onnx_inference;

import kataglyphis.log;

// The session is OxidANT's (crates/ort): this file keeps the engine's types, its lock and its error codes.
namespace kataglyphis::inference {

namespace {

    namespace bridge = kataglyphis::oxidant::accel::session;
    using antfrastructure::utf8_paths::utf8_text;

    auto bytes(std::string_view text) -> rust::Slice<const std::uint8_t>
    { return { reinterpret_cast<const std::uint8_t *>(text.data()), text.size() }; }

    auto error_of(bridge::Status status, OnnxError otherwise) -> OnnxError
    {
        switch (status) {
        case bridge::Status::Settings:
            return OnnxError::SessionCreationFailed;
        case bridge::Status::Profiling:
            return OnnxError::ProfilingFailed;
        case bridge::Status::ProviderUnavailable:
            return OnnxError::ProviderUnavailable;
        case bridge::Status::Model:
            return OnnxError::ModelLoadFailed;
        case bridge::Status::NotOpen:
            return OnnxError::SessionNotInitialized;
        case bridge::Status::InputShape:
            return OnnxError::InvalidInputShape;
        case bridge::Status::Input:
            return OnnxError::InputAllocationFailed;
        case bridge::Status::Run:
            return OnnxError::InferenceFailed;
        case bridge::Status::OutputType:
            return OnnxError::InvalidOutputType;
        case bridge::Status::NotProfiling:
            return OnnxError::ProfilingNotEnabled;
        case bridge::Status::Ok:
        case bridge::Status::Failed:
            break;
        }
        return otherwise;
    }

    // The error of a failed call, whose reason the log keeps: the code alone tells a user too little.
    auto failed(const bridge::Failure &failure, OnnxError otherwise) -> std::unexpected<OnnxError>
    {
        log::drain_oxidant();
        log::error("ONNX Runtime: {}", std::string(failure.reason));
        return std::unexpected(error_of(failure.status, otherwise));
    }

    auto input_of(std::string_view name, std::span<const float> data, const TensorShape &shape) -> bridge::Input
    {
        return { .name = bytes(name),
            .values = { data.data(), data.size() },
            .shape = { shape.dimensions.data(), shape.dimensions.size() } };
    }

    auto run_session(const bridge::Session &session, std::span<const bridge::Input> inputs)
      -> std::expected<InferenceResult, OnnxError>
    {
        const auto outputs = session.run({ inputs.data(), inputs.size() });
        if (const auto failure = outputs->failure(); failure.status != bridge::Status::Ok) {
            return failed(failure, OnnxError::InferenceFailed);
        }
        InferenceResult result;
        result.inference_time_ms = outputs->milliseconds();
        result.outputs.reserve(outputs->count());
        for (std::size_t i = 0; i < outputs->count(); ++i) {
            const auto shape = outputs->shape(i);
            const auto values = outputs->values(i);
            auto &output = result.outputs.emplace_back();
            output.shape.dimensions.assign(shape.begin(), shape.end());
            output.data.assign(values.begin(), values.end());
        }
        return result;
    }

    auto declared_shape(const bridge::Declared &declared, OnnxError not_a_tensor)
      -> std::expected<DeclaredShape, OnnxError>
    {
        if (!declared.known) { return std::unexpected(OnnxError::OutputNotFound); }
        if (!declared.tensor) { return std::unexpected(not_a_tensor); }
        DeclaredShape shape;
        shape.dimensions.reserve(declared.sides.size());
        for (const auto side : declared.sides) {
            shape.dimensions.push_back(side < 0 ? std::nullopt : std::optional{ static_cast<std::size_t>(side) });
        }
        return shape;
    }

    auto names_of(const rust::Vec<rust::String> &names) -> std::vector<std::string>
    { return { names.begin(), names.end() }; }

    auto text_of(const bridge::Text &text, OnnxError otherwise) -> std::expected<std::string, OnnxError>
    {
        if (text.failure.status == bridge::Status::Ok) { return std::string(text.text); }
        // The caller asked at the wrong moment, which the code says.
        if (text.failure.status == bridge::Status::NotOpen || text.failure.status == bridge::Status::NotProfiling) {
            return std::unexpected(error_of(text.failure.status, otherwise));
        }
        return failed(text.failure, otherwise);
    }

}// namespace

struct OnnxInferenceEngine::Impl
{
    // Shared for a run: OxidANT's session takes several at once, and holds DirectML's apart itself.
    mutable std::shared_mutex mutex;
    rust::Box<bridge::Session> session = bridge::new_session();
    // Why the last initialize failed; the code says which kind.
    struct Failure
    {
        std::optional<OnnxError> code;
        std::string reason;
    } failure;
};

OnnxInferenceEngine::OnnxInferenceEngine() : impl_(std::make_unique<Impl>()) {}

OnnxInferenceEngine::~OnnxInferenceEngine() = default;

OnnxInferenceEngine::OnnxInferenceEngine(OnnxInferenceEngine &&) noexcept = default;

auto OnnxInferenceEngine::operator=(OnnxInferenceEngine &&) noexcept -> OnnxInferenceEngine & = default;

auto OnnxInferenceEngine::initialize(const SessionConfig &config) -> std::expected<void, OnnxError>
{
    const std::unique_lock lock(impl_->mutex);
    impl_->failure = {};
    if (config.enable_cuda && config.execution_provider != ExecutionProvider::Cpu
        && config.execution_provider != ExecutionProvider::Cuda) {
        // A failed initialisation leaves the engine uninitialised, never with the session before.
        impl_->session = bridge::new_session();
        impl_->failure = { .code = OnnxError::SessionCreationFailed,
            .reason = "enable_cuda names CUDA, execution_provider another one" };
        return std::unexpected(OnnxError::SessionCreationFailed);
    }
    name_linked_runtime();
    const std::string model = utf8_text(config.model_path);
    const std::string profile = utf8_text(config.profiling_prefix);
    const auto provider = config.enable_cuda ? ExecutionProvider::Cuda : config.execution_provider;
    const auto opened = impl_->session->open({
      .model = bytes(model),
      .provider = static_cast<bridge::Provider>(provider),
      .device_id = config.device_id,
      .intra_threads = config.intra_op_num_threads,
      .inter_threads = config.inter_op_num_threads,
      .parallel = config.execution_mode == ExecutionMode::Parallel,
      .memory_pattern = config.enable_memory_pattern,
      .profile_prefix = bytes(profile),
    });
    if (opened.status != bridge::Status::Ok) {
        auto error = failed(opened, OnnxError::SessionCreationFailed);
        impl_->failure = { .code = error.error(), .reason = std::string(opened.reason) };
        return error;
    }
    log::drain_oxidant();
    return {};
}

auto OnnxInferenceEngine::is_initialized() const -> bool
{
    const std::shared_lock lock(impl_->mutex);
    return impl_->session->is_open();
}

auto OnnxInferenceEngine::end_profiling() -> std::expected<std::string, OnnxError>
{
    const std::unique_lock lock(impl_->mutex);
    return text_of(impl_->session->end_profiling(), OnnxError::ProfilingFailed);
}

auto OnnxInferenceEngine::run_inference(std::span<const float> input_data,
  const TensorShape &input_shape,
  const std::string &input_name) -> std::expected<InferenceResult, OnnxError>
{
    const std::shared_lock lock(impl_->mutex);
    const auto input = input_of(input_name, input_data, input_shape);
    return run_session(*impl_->session, { &input, 1 });
}

auto OnnxInferenceEngine::run_inference_multi_input(const std::vector<std::pair<std::string, TensorData>> &inputs)
  -> std::expected<InferenceResult, OnnxError>
{
    const std::shared_lock lock(impl_->mutex);
    std::vector<bridge::Input> named;
    named.reserve(inputs.size());
    for (const auto &[name, tensor] : inputs) { named.push_back(input_of(name, tensor.data, tensor.shape)); }
    return run_session(*impl_->session, named);
}

auto OnnxInferenceEngine::get_input_names() const -> std::vector<std::string>
{
    const std::shared_lock lock(impl_->mutex);
    return names_of(impl_->session->input_names());
}

auto OnnxInferenceEngine::get_output_names() const -> std::vector<std::string>
{
    const std::shared_lock lock(impl_->mutex);
    return names_of(impl_->session->output_names());
}

auto OnnxInferenceEngine::get_input_shape(const std::string &name) const -> std::expected<DeclaredShape, OnnxError>
{
    const std::shared_lock lock(impl_->mutex);
    if (!impl_->session->is_open()) { return std::unexpected(OnnxError::SessionNotInitialized); }
    return declared_shape(impl_->session->input_shape(bytes(name)), OnnxError::InvalidInputType);
}

auto OnnxInferenceEngine::get_output_shape(const std::string &name) const -> std::expected<DeclaredShape, OnnxError>
{
    const std::shared_lock lock(impl_->mutex);
    if (!impl_->session->is_open()) { return std::unexpected(OnnxError::SessionNotInitialized); }
    return declared_shape(impl_->session->output_shape(bytes(name)), OnnxError::InvalidOutputType);
}

auto OnnxInferenceEngine::get_custom_metadata(const std::string &key) const -> std::expected<std::string, OnnxError>
{
    const std::shared_lock lock(impl_->mutex);
    return text_of(impl_->session->custom_metadata(bytes(key)), OnnxError::ModelLoadFailed);
}

auto OnnxInferenceEngine::provider_error() const -> std::string
{
    const std::shared_lock lock(impl_->mutex);
    return impl_->failure.code == OnnxError::ProviderUnavailable ? impl_->failure.reason : std::string{};
}

auto OnnxInferenceEngine::last_error() const -> std::string
{
    const std::shared_lock lock(impl_->mutex);
    return impl_->failure.reason;
}

auto OnnxInferenceEngine::applied_intra_op_num_threads() const -> int
{
    const std::shared_lock lock(impl_->mutex);
    return impl_->session->intra_threads();
}

KATAGLYPHIS_CPP_API auto provider_available(ExecutionProvider provider) -> bool
{
    name_linked_runtime();
    return bridge::provider_available(static_cast<bridge::Provider>(provider));
}

KATAGLYPHIS_CPP_API auto register_plugin(ExecutionProvider provider) -> std::expected<void, std::string>
{
    name_linked_runtime();
    const auto registered = bridge::register_plugin(static_cast<bridge::Provider>(provider));
    log::drain_oxidant();
    if (registered.status != bridge::Status::Ok) { return std::unexpected(std::string(registered.reason)); }
    return {};
}

KATAGLYPHIS_CPP_API auto shipped_ort_threads() -> int { return bridge::shipped_threads(); }

KATAGLYPHIS_CPP_API auto create_default_session_config(const std::filesystem::path &model_path) -> SessionConfig
{
    SessionConfig config;
    config.model_path = model_path;
    return config;
}

}// namespace kataglyphis::inference
