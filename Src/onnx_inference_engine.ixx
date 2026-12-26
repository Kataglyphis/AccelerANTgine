module;

#include "kataglyphis_export.h"
#include <cstddef>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module kataglyphis.onnx_inference;

export import kataglyphis.execution_provider;

export namespace kataglyphis::inference {

enum class OnnxError {
    SessionCreationFailed,
    ModelLoadFailed,
    InputAllocationFailed,
    OutputAllocationFailed,
    InferenceFailed,
    InvalidInputShape,
    InvalidInputType,
    // Returned by nothing; kept so the Python binding's numbers after it stay where they are.
    MemoryAllocationError,
    SessionNotInitialized,
    OutputNotFound,
    InvalidOutputType,
    InvalidOutputShape,
    ProfilingNotEnabled,
    ProfilingFailed,
    ProviderUnavailable,
    // No frame came in time; the stream may still deliver.
    FrameTimeout,
    // The stream has ended; no frame will come.
    EndOfStream,
    // Appended from here, so every value above keeps its number (owner decision).
    // The video pipeline's launch line did not parse.
    PipelineParseFailed,
    // GStreamer itself did not start.
    MediaInitFailed,
    // An element of the stream failed; its reason is the pipeline's stream_error().
    StreamBroken
};

// The value's own name, for a log line, a message or a binding; no default, so a new value fails the build here.
[[nodiscard]] constexpr auto to_string(OnnxError error) noexcept -> std::string_view
{
    switch (error) {
    case OnnxError::SessionCreationFailed:
        return "SessionCreationFailed";
    case OnnxError::ModelLoadFailed:
        return "ModelLoadFailed";
    case OnnxError::InputAllocationFailed:
        return "InputAllocationFailed";
    case OnnxError::OutputAllocationFailed:
        return "OutputAllocationFailed";
    case OnnxError::InferenceFailed:
        return "InferenceFailed";
    case OnnxError::InvalidInputShape:
        return "InvalidInputShape";
    case OnnxError::InvalidInputType:
        return "InvalidInputType";
    case OnnxError::MemoryAllocationError:
        return "MemoryAllocationError";
    case OnnxError::SessionNotInitialized:
        return "SessionNotInitialized";
    case OnnxError::OutputNotFound:
        return "OutputNotFound";
    case OnnxError::InvalidOutputType:
        return "InvalidOutputType";
    case OnnxError::InvalidOutputShape:
        return "InvalidOutputShape";
    case OnnxError::ProfilingNotEnabled:
        return "ProfilingNotEnabled";
    case OnnxError::ProfilingFailed:
        return "ProfilingFailed";
    case OnnxError::ProviderUnavailable:
        return "ProviderUnavailable";
    case OnnxError::FrameTimeout:
        return "FrameTimeout";
    case OnnxError::EndOfStream:
        return "EndOfStream";
    case OnnxError::PipelineParseFailed:
        return "PipelineParseFailed";
    case OnnxError::MediaInitFailed:
        return "MediaInitFailed";
    case OnnxError::StreamBroken:
        return "StreamBroken";
    }
    return "UnknownError";
}

// Exported: a member defined in a module interface is not inline, so importers link against this one.
struct KATAGLYPHIS_CPP_API TensorShape
{
    std::vector<std::size_t> dimensions;

    [[nodiscard]] auto total_elements() const -> std::size_t
    {
        std::size_t total = 1;
        for (auto dim : dimensions) { total *= dim; }
        return total;
    }
};

// A model input's or output's shape as its file declares it; an empty dimension is dynamic, -1 in ONNX Runtime.
struct DeclaredShape
{ std::vector<std::optional<std::size_t>> dimensions; };

struct TensorData
{
    std::vector<float> data;
    TensorShape shape;
};

struct InferenceResult
{
    std::vector<TensorData> outputs;
    double inference_time_ms{};
};

enum class ExecutionMode { Sequential, Parallel };

// The family's ORT pool: usable CPUs but one, 1 to 8 (owner decision); ORT's own default ignores the affinity mask.
[[nodiscard]] KATAGLYPHIS_CPP_API auto shipped_ort_threads() -> int;

struct SessionConfig
{
    std::filesystem::path model_path;
    int intra_op_num_threads = shipped_ort_threads();
    int inter_op_num_threads = shipped_ort_threads();
    bool enable_cuda = false;
    bool enable_memory_pattern = true;
    ExecutionMode execution_mode{ ExecutionMode::Sequential };
    ExecutionProvider execution_provider{ ExecutionProvider::Cpu };
    int device_id = 0;
    std::filesystem::path profiling_prefix;
};

class KATAGLYPHIS_CPP_API OnnxInferenceEngine
{
  public:
    OnnxInferenceEngine();
    ~OnnxInferenceEngine();

    OnnxInferenceEngine(const OnnxInferenceEngine &) = delete;
    auto operator=(const OnnxInferenceEngine &) -> OnnxInferenceEngine & = delete;
    OnnxInferenceEngine(OnnxInferenceEngine && /*other*/) noexcept;
    auto operator=(OnnxInferenceEngine && /*other*/) noexcept -> OnnxInferenceEngine &;

    [[nodiscard]] auto initialize(const SessionConfig &config) -> std::expected<void, OnnxError>;

    [[nodiscard]] auto is_initialized() const -> bool;

    [[nodiscard]] auto end_profiling() -> std::expected<std::string, OnnxError>;

    [[nodiscard]] auto run_inference(std::span<const float> input_data,
      const TensorShape &input_shape,
      const std::string &input_name = "input") -> std::expected<InferenceResult, OnnxError>;

    // The same run on the caller's own buffer, without the copy; nothing may write to it until the call returns.
    [[nodiscard]] auto run_inference_in_place(std::span<float> input_data,
      const TensorShape &input_shape,
      const std::string &input_name = "input") -> std::expected<InferenceResult, OnnxError>;

    [[nodiscard]] auto run_inference_multi_input(const std::vector<std::pair<std::string, TensorData>> &inputs)
      -> std::expected<InferenceResult, OnnxError>;

    [[nodiscard]] auto get_input_names() const -> std::vector<std::string>;
    [[nodiscard]] auto get_output_names() const -> std::vector<std::string>;
    [[nodiscard]] auto get_input_shape(const std::string &name) const -> std::expected<DeclaredShape, OnnxError>;
    [[nodiscard]] auto get_output_shape(const std::string &name) const -> std::expected<DeclaredShape, OnnxError>;
    // The model's custom metadata value for key; empty when absent.
    [[nodiscard]] auto get_custom_metadata(const std::string &key) const -> std::expected<std::string, OnnxError>;
    // Why the last initialize returned ProviderUnavailable; empty otherwise.
    [[nodiscard]] auto provider_error() const -> std::string;
    // Why the last initialize failed, ONNX Runtime's own words where it gave them; empty after a success.
    [[nodiscard]] auto last_error() const -> std::string;
    // The intra-op thread count the session options were given; 0 before initialize.
    [[nodiscard]] auto applied_intra_op_num_threads() const -> int;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Whether the loaded ONNX Runtime was built with provider; for a plugin provider, whether its module is on disk.
[[nodiscard]] KATAGLYPHIS_CPP_API auto provider_available(ExecutionProvider provider) -> bool;

// Makes a plugin provider known to every library that shares this ONNX Runtime; any other provider needs nothing.
[[nodiscard]] KATAGLYPHIS_CPP_API auto register_plugin(ExecutionProvider provider) -> std::expected<void, std::string>;

[[nodiscard]] KATAGLYPHIS_CPP_API auto create_default_session_config(const std::filesystem::path &model_path)
  -> SessionConfig;

}// namespace kataglyphis::inference
