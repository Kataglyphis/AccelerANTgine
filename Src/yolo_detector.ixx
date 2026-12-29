module;

#include "kataglyphis_export.h"
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module kataglyphis.yolo_detector;

import kataglyphis.onnx_inference;
import kataglyphis.gstreamer_pipeline;
import kataglyphis.toml_config;

export namespace kataglyphis::detection {

using OnnxError = inference::OnnxError;

struct BoundingBox
{
    float x{ 0.0F };
    float y{ 0.0F };
    float width{ 0.0F };
    float height{ 0.0F };
    float confidence{ 0.0F };
    int class_id{ -1 };
    std::string class_name;
};

struct DetectionResult
{
    std::vector<BoundingBox> boxes;
    double inference_time_ms{ 0.0 };
    std::uint32_t original_width{ 0 };
    std::uint32_t original_height{ 0 };
};

// How the model's output rows are laid out; the export decides, so the caller names it.
enum class YoloOutputLayout {
    CenterObjectnessScores,// YOLOv5: cx, cy, w, h, objectness, one score per class
    CornersScoreClass,// end-to-end exports (DEIM, YOLOv10): x1, y1, x2, y2, score, class index
    CenterScoresByAnchor,// YOLOv8 and YOLO11: [1, 4 + classes, anchors], each column cx, cy, w, h, class scores
    Auto,// the model's kataglyphis.output metadata decides; a model without it fails initialize
};

// The layout a kataglyphis.output metadata value names, or nothing for an unknown value.
[[nodiscard]] KATAGLYPHIS_CPP_API auto layout_from_metadata(std::string_view value) -> std::optional<YoloOutputLayout>;

enum class FramePreprocessMode { Stretch, Letterbox };

// How a frame was fitted into the model input, and its size; a size of zero is unset and decode_detections refuses it.
struct FrameMapping
{
    float scale_x{ 1.0F };
    float scale_y{ 1.0F };
    float pad_x{ 0.0F };
    float pad_y{ 0.0F };
    std::uint32_t frame_width{ 0 };
    std::uint32_t frame_height{ 0 };
};

struct PreprocessedFrame
{
    std::vector<float> data;
    FrameMapping mapping;
};

[[nodiscard]] KATAGLYPHIS_CPP_API auto preprocess_frame(const gstreamer::BufferInfo &buffer,
  std::uint32_t width,
  std::uint32_t height,
  FramePreprocessMode mode = FramePreprocessMode::Stretch) -> std::expected<PreprocessedFrame, OnnxError>;

// The same into `result`, whose buffer a caller keeps from frame to frame; its values equal preprocess_frame's.
[[nodiscard]] KATAGLYPHIS_CPP_API auto preprocess_frame_into(const gstreamer::BufferInfo &buffer,
  std::uint32_t width,
  std::uint32_t height,
  FramePreprocessMode mode,
  PreprocessedFrame &result) -> std::expected<void, OnnxError>;

struct YoloConfig
{
    std::filesystem::path model_path;
    float confidence_threshold{ 0.25F };
    float nms_threshold{ 0.45F };
    std::uint32_t input_width{ 640 };
    std::uint32_t input_height{ 640 };
    int num_classes{ 80 };
    YoloOutputLayout output_layout{ YoloOutputLayout::CenterObjectnessScores };
    FramePreprocessMode preprocess_mode{ FramePreprocessMode::Stretch };
    inference::ExecutionProvider execution_provider{ inference::ExecutionProvider::Cpu };
    int device_id = 0;
    // One thread each makes an instruction count repeatable (the cachegrind check); the defaults are the engine's.
    int intra_op_num_threads{ inference::shipped_ort_threads() };
    int inter_op_num_threads{ inference::shipped_ort_threads() };
    // Names by class index; empty keeps the built-in COCO names.
    std::vector<std::string> labels;
};

// A detector config from the [model] table; an unknown output_layout is InvalidValue, unset keeps the default.
[[nodiscard]] KATAGLYPHIS_CPP_API auto yolo_config_from(const config::ModelConfig &model)
  -> std::expected<YoloConfig, config::ConfigError>;

// Raw rows to boxes cut to mapping's frame; the two raw layouts suppress overlaps first, every corner row stays.
[[nodiscard]] KATAGLYPHIS_CPP_API auto decode_detections(const inference::TensorData &output,
  const YoloConfig &config,
  const FrameMapping &mapping) -> std::expected<std::vector<BoundingBox>, OnnxError>;

// The same with one box per object, as the detector gives it: a corner row on a better one of its class goes.
[[nodiscard]] KATAGLYPHIS_CPP_API auto decode_objects(const inference::TensorData &output,
  const YoloConfig &config,
  const FrameMapping &mapping) -> std::expected<std::vector<BoundingBox>, OnnxError>;

class KATAGLYPHIS_CPP_API YoloDetector
{
  public:
    YoloDetector();
    ~YoloDetector();

    YoloDetector(const YoloDetector &) = delete;
    auto operator=(const YoloDetector &) -> YoloDetector & = delete;
    YoloDetector(YoloDetector && /*other*/) noexcept;
    auto operator=(YoloDetector && /*other*/) noexcept -> YoloDetector &;

    [[nodiscard]] auto initialize(const YoloConfig &config) -> std::expected<void, OnnxError>;

    [[nodiscard]] auto initialize(const YoloConfig &config, const std::filesystem::path &profiling_prefix)
      -> std::expected<void, OnnxError>;

    [[nodiscard]] auto is_initialized() const -> bool;

    [[nodiscard]] auto end_profiling() -> std::expected<std::string, OnnxError>;

    // The layout initialize settled on, Auto resolved from the model.
    [[nodiscard]] auto output_layout() const -> YoloOutputLayout;

    // The intra-op thread count the ORT session options were given.
    [[nodiscard]] auto applied_intra_op_num_threads() const -> int;
    // Why the last initialize failed in the engine, ONNX Runtime's words; empty after a success or a config check.
    [[nodiscard]] auto last_error() const -> std::string;

    [[nodiscard]] auto detect(std::span<const float> image_data, std::uint32_t width, std::uint32_t height)
      -> std::expected<DetectionResult, OnnxError>;

    [[nodiscard]] auto detect_from_gstreamer(gstreamer::GStreamerPipeline &pipeline, std::uint32_t timeout_ms = 5000)
      -> std::expected<DetectionResult, OnnxError>;

    [[nodiscard]] auto detect_frame(const gstreamer::BufferInfo &frame) -> std::expected<DetectionResult, OnnxError>;
    // The same with the caller's scratch input, which one caller reuses frame after frame.
    [[nodiscard]] auto detect_frame(const gstreamer::BufferInfo &frame, PreprocessedFrame &scratch)
      -> std::expected<DetectionResult, OnnxError>;

    static auto get_coco_class_name(int class_id) -> std::string_view;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;

    auto post_process(const inference::InferenceResult &raw_output, const FrameMapping &mapping)
      -> std::expected<DetectionResult, OnnxError>;
};

struct VideoDetectionConfig
{
    YoloConfig yolo_config;
    gstreamer::PipelineConfig gstreamer_config;
};

// What a running pipeline did: a detector slower than its live source shows here as dropped frames.
struct VideoDetectionStats
{
    std::uint64_t frames{ 0 };
    std::uint64_t errors{ 0 };
    // Frames the source made between two that reached the detector, from their timestamps and the caps' rate.
    std::uint64_t dropped{ 0 };
    double last_inference_ms{ 0.0 };
    std::uint64_t first_timestamp_ns{ 0 };
    std::uint64_t last_timestamp_ns{ 0 };
};

class KATAGLYPHIS_CPP_API VideoDetectorPipeline
{
  public:
    VideoDetectorPipeline();
    ~VideoDetectorPipeline();

    VideoDetectorPipeline(const VideoDetectorPipeline &) = delete;
    auto operator=(const VideoDetectorPipeline &) -> VideoDetectorPipeline & = delete;
    VideoDetectorPipeline(VideoDetectorPipeline && /*other*/) noexcept;
    auto operator=(VideoDetectorPipeline && /*other*/) noexcept -> VideoDetectorPipeline &;

    [[nodiscard]] auto initialize(const VideoDetectionConfig &config) -> std::expected<void, OnnxError>;

    [[nodiscard]] auto initialize(const VideoDetectionConfig &config, const std::filesystem::path &profiling_prefix)
      -> std::expected<void, OnnxError>;

    [[nodiscard]] auto start() -> std::expected<void, gstreamer::GStreamerError>;
    // Refused from inside a frame, detection or error callback: call request_stop() there.
    [[nodiscard]] auto stop() -> std::expected<void, gstreamer::GStreamerError>;
    [[nodiscard]] auto pause() -> std::expected<void, gstreamer::GStreamerError>;

    // Safe from any thread, a callback included: the stream ends after the current frame, has_ended() says so.
    auto request_stop() -> void;

    // The three callbacks run on GStreamer's streaming thread, one frame at a time.
    auto set_detection_callback(std::function<void(const DetectionResult &, const gstreamer::BufferInfo &)> callback)
      -> void;

    auto set_frame_callback(std::function<void(const gstreamer::BufferInfo &)> callback) -> void;

    auto set_error_callback(std::function<void(OnnxError)> callback) -> void;
    [[nodiscard]] auto last_error() const -> std::optional<OnnxError>;

    [[nodiscard]] auto is_running() const -> bool;

    // The callbacks only fire for frames, so a stream that ended on its own is asked for here.
    [[nodiscard]] auto has_ended() const -> bool;
    [[nodiscard]] auto stream_error() const -> std::optional<std::string>;

    [[nodiscard]] auto stats() const -> VideoDetectionStats;

    [[nodiscard]] auto end_profiling() -> std::expected<std::string, OnnxError>;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

[[nodiscard]] KATAGLYPHIS_CPP_API auto camera_detection_pipeline_description(const std::string &device,
  std::uint32_t width,
  std::uint32_t height,
  std::uint32_t fps) -> std::string;

// Everything after the camera's source element, so a test runs the live tail behind videotestsrc is-live=true.
[[nodiscard]] KATAGLYPHIS_CPP_API auto
  camera_detection_pipeline_tail(std::uint32_t width, std::uint32_t height, std::uint32_t fps) -> std::string;

// Lossless reads at the detector's pace, as a file wants; Live keeps only the newest frame, as an RTSP camera wants.
enum class VideoPace { Lossless, Live };

[[nodiscard]] KATAGLYPHIS_CPP_API auto video_detection_pipeline_description(const std::string &video_source,
  std::uint32_t width,
  std::uint32_t height,
  VideoPace pace = VideoPace::Lossless) -> std::string;

// Everything after the decoder, so a test runs either pace behind a test source.
[[nodiscard]] KATAGLYPHIS_CPP_API auto video_detection_pipeline_tail(std::uint32_t width,
  std::uint32_t height,
  VideoPace pace = VideoPace::Lossless) -> std::string;

[[nodiscard]] KATAGLYPHIS_CPP_API auto create_camera_detection_pipeline(const std::string &device,
  const std::filesystem::path &model_path,
  std::uint32_t width = 640,
  std::uint32_t height = 480,
  std::uint32_t fps = 30) -> std::expected<VideoDetectorPipeline, OnnxError>;

[[nodiscard]] KATAGLYPHIS_CPP_API auto create_camera_detection_pipeline(const std::string &device,
  const YoloConfig &config,
  std::uint32_t width = 640,
  std::uint32_t height = 480,
  std::uint32_t fps = 30) -> std::expected<VideoDetectorPipeline, OnnxError>;

[[nodiscard]] KATAGLYPHIS_CPP_API auto create_video_detection_pipeline(const std::string &video_source,
  const std::filesystem::path &model_path,
  std::uint32_t width = 640,
  std::uint32_t height = 480,
  VideoPace pace = VideoPace::Lossless) -> std::expected<VideoDetectorPipeline, OnnxError>;

[[nodiscard]] KATAGLYPHIS_CPP_API auto create_video_detection_pipeline(const std::string &video_source,
  const YoloConfig &config,
  std::uint32_t width = 640,
  std::uint32_t height = 480,
  VideoPace pace = VideoPace::Lossless) -> std::expected<VideoDetectorPipeline, OnnxError>;

}// namespace kataglyphis::detection
