#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/filesystem.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/pair.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/vector.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

import kataglyphis.inference;
import kataglyphis.config_loader;
import kataglyphis.text_generation;
#if HAS_ONNXRUNTIME
import kataglyphis.onnx_inference;
import kataglyphis.yolo_detector;
import kataglyphis.gstreamer_pipeline;
#endif

namespace nb = nanobind;
using namespace nb::literals;

// Fields carry nb::lock_self(): without the GIL two threads could write one std::string at once.

namespace {

template<typename T>
auto unwrap_config(std::expected<T, kataglyphis::config::ConfigError> &&result, const char *context) -> T
{
    if (!result) { throw std::invalid_argument(std::format("{} failed: {}", context, to_string(result.error()))); }
    return std::move(*result);
}

#if HAS_ONNXRUNTIME

// OnnxRuntimeError, made once in the module's init; a RuntimeError, so callers that catch that still do.
PyObject *g_onnx_error = nullptr;

// The failure as Python sees it: the code as .code, ONNX Runtime's words as .reason and behind the code in the text.
[[noreturn]] void
  raise_onnx(const char *context, kataglyphis::inference::OnnxError error, const std::string &reason = {})
{
    std::string message = std::format("{} failed: {}", context, to_string(error));
    if (!reason.empty()) { message += ": " + reason; }
    nb::object exception = nb::borrow(g_onnx_error)(message);
    exception.attr("code") = nb::cast(error);
    exception.attr("reason") = reason;
    PyErr_SetObject(g_onnx_error, exception.ptr());
    throw nb::python_error();
}

using CpuFloatArray = nb::ndarray<const float, nb::c_contig, nb::device::cpu>;
// A camera frame as Python holds it: height x width x 3 (RGB) or 4 (RGBA) bytes, rows packed.
using CpuFrameArray = nb::ndarray<const std::uint8_t, nb::ndim<3>, nb::c_contig, nb::device::cpu>;

// The frame as the C++ frame path takes it; the channel count names the format, as numpy arrays carry none.
auto frame_from_array(const CpuFrameArray &image) -> kataglyphis::gstreamer::BufferInfo
{
    const auto channels = image.shape(2);
    if (channels != 3 && channels != 4) {
        throw std::invalid_argument("image must be height x width x 3 (RGB) or 4 (RGBA) uint8; convert BGR first");
    }
    if (image.shape(0) == 0 || image.shape(1) == 0 || image.shape(0) > UINT32_MAX || image.shape(1) > UINT32_MAX) {
        throw std::invalid_argument("image dimensions must be positive 32-bit values");
    }
    kataglyphis::gstreamer::BufferInfo frame;
    const auto *bytes = reinterpret_cast<const std::byte *>(image.data());
    frame.data.assign(bytes, bytes + image.size());
    frame.size = frame.data.size();
    frame.metadata.width = static_cast<std::uint32_t>(image.shape(1));
    frame.metadata.height = static_cast<std::uint32_t>(image.shape(0));
    frame.metadata.format = channels == 3 ? "RGB" : "RGBA";
    return frame;
}

// The model input as numpy, 3 x height x width float32; the vector moves to the heap behind a capsule.
auto planes_to_numpy(std::vector<float> &&planes, std::uint32_t width, std::uint32_t height)
  -> nb::ndarray<nb::numpy, float>
{
    auto data = std::make_unique<std::vector<float>>(std::move(planes));
    const std::array<std::size_t, 3> shape{ 3, height, width };
    nb::capsule owner(data.get(), [](void *ptr) noexcept { delete static_cast<std::vector<float> *>(ptr); });
    float *raw = data->data();
    data.release();
    return { raw, shape.size(), shape.data(), owner };
}

auto yolo_image_dimensions(const CpuFloatArray &image, std::uint32_t width, std::uint32_t height)
  -> std::pair<std::uint32_t, std::uint32_t>
{
    std::size_t spatial = 0;
    if (image.ndim() == 3 && image.shape(0) == 3) {
        spatial = 1;
    } else if (image.ndim() == 4 && image.shape(0) == 1 && image.shape(1) == 3) {
        spatial = 2;
    } else if (image.ndim() >= 3) {
        throw std::invalid_argument("image must have CHW or single-batch NCHW layout, with 3 RGB channels");
    }
    if ((width == 0) != (height == 0)) {
        throw std::invalid_argument("width and height must both be specified or both omitted");
    }
    if (width != 0) { return { width, height }; }
    if (spatial == 0) { throw std::invalid_argument("width and height are required for a flattened image"); }
    const auto image_height = image.shape(spatial);
    const auto image_width = image.shape(spatial + 1);
    if (image_height == 0 || image_width == 0 || image_height > UINT32_MAX || image_width > UINT32_MAX) {
        throw std::invalid_argument("image dimensions must be positive 32-bit values");
    }
    return { static_cast<std::uint32_t>(image_width), static_cast<std::uint32_t>(image_height) };
}

auto shape_from_array(const CpuFloatArray &array) -> kataglyphis::inference::TensorShape
{
    kataglyphis::inference::TensorShape shape;
    shape.dimensions.reserve(array.ndim());
    for (std::size_t i = 0; i < array.ndim(); ++i) { shape.dimensions.push_back(array.shape(i)); }
    return shape;
}

// Zero-copy: the vector moves to the heap and a capsule frees it when the last array reference dies.
auto tensor_to_numpy(kataglyphis::inference::TensorData &&tensor) -> nb::ndarray<nb::numpy, float>
{
    auto data = std::make_unique<std::vector<float>>(std::move(tensor.data));
    std::vector<std::size_t> shape = tensor.shape.dimensions;
    if (shape.empty()) { shape.push_back(data->size()); }
    nb::capsule owner(data.get(), [](void *ptr) noexcept { delete static_cast<std::vector<float> *>(ptr); });
    float *raw = data->data();
    data.release();
    return { raw, shape.size(), shape.data(), owner };
}

struct PyInferenceResult
{
    std::vector<nb::object> outputs;
    double inference_time_ms{};
};

auto make_py_result(kataglyphis::inference::InferenceResult &&result) -> PyInferenceResult
{
    PyInferenceResult converted;
    converted.inference_time_ms = result.inference_time_ms;
    converted.outputs.reserve(result.outputs.size());
    for (auto &tensor : result.outputs) { converted.outputs.push_back(nb::cast(tensor_to_numpy(std::move(tensor)))); }
    return converted;
}

void bind_onnx_enums(nb::module_ &m)
{
    using namespace kataglyphis::inference;

    nb::enum_<OnnxError>(m, "OnnxError")
      .value("SessionCreationFailed", OnnxError::SessionCreationFailed)
      .value("ModelLoadFailed", OnnxError::ModelLoadFailed)
      .value("InputAllocationFailed", OnnxError::InputAllocationFailed)
      .value("OutputAllocationFailed", OnnxError::OutputAllocationFailed)
      .value("InferenceFailed", OnnxError::InferenceFailed)
      .value("InvalidInputShape", OnnxError::InvalidInputShape)
      .value("InvalidInputType", OnnxError::InvalidInputType)
      .value("MemoryAllocationError", OnnxError::MemoryAllocationError)
      .value("SessionNotInitialized", OnnxError::SessionNotInitialized)
      .value("OutputNotFound", OnnxError::OutputNotFound)
      .value("InvalidOutputType", OnnxError::InvalidOutputType)
      .value("InvalidOutputShape", OnnxError::InvalidOutputShape)
      .value("ProfilingNotEnabled", OnnxError::ProfilingNotEnabled)
      .value("ProfilingFailed", OnnxError::ProfilingFailed)
      .value("ProviderUnavailable", OnnxError::ProviderUnavailable)
      .value("FrameTimeout", OnnxError::FrameTimeout)
      .value("EndOfStream", OnnxError::EndOfStream)
      .value("PipelineParseFailed", OnnxError::PipelineParseFailed)
      .value("MediaInitFailed", OnnxError::MediaInitFailed)
      .value("StreamBroken", OnnxError::StreamBroken);

    nb::enum_<ExecutionMode>(m, "ExecutionMode")
      .value("Sequential", ExecutionMode::Sequential)
      .value("Parallel", ExecutionMode::Parallel);
}

void bind_session_config(nb::module_ &m)
{
    using namespace kataglyphis::inference;

    nb::class_<SessionConfig>(m, "SessionConfig")
      .def(nb::init<>())
      .def_rw("model_path", &SessionConfig::model_path, nb::lock_self())
      .def_rw("intra_op_num_threads", &SessionConfig::intra_op_num_threads, nb::lock_self())
      .def_rw("inter_op_num_threads", &SessionConfig::inter_op_num_threads, nb::lock_self())
      .def_rw("enable_cuda", &SessionConfig::enable_cuda, nb::lock_self())
      .def_rw("enable_memory_pattern", &SessionConfig::enable_memory_pattern, nb::lock_self())
      .def_rw("execution_mode", &SessionConfig::execution_mode, nb::lock_self())
      .def_rw("execution_provider", &SessionConfig::execution_provider, nb::lock_self())
      .def_rw("device_id", &SessionConfig::device_id, nb::lock_self())
      .def_rw("profiling_prefix", &SessionConfig::profiling_prefix, nb::lock_self());
    // Stops the build when SessionConfig gains a field, so someone decides whether Python sees it.
    [[maybe_unused]] const auto &[session_model,
      session_intra,
      session_inter,
      session_cuda,
      session_memory_pattern,
      session_mode,
      session_provider,
      session_device,
      session_profiling] = SessionConfig{};

    m.def("shipped_ort_threads",
      &shipped_ort_threads,
      "ONNX Runtime threads a new config gets: usable CPUs but one, 1 to 8.");

    m.def("default_session_config",
      &create_default_session_config,
      "model_path"_a,
      "Create a SessionConfig with sensible defaults for the given model.");
}

void bind_inference_result(nb::module_ &m)
{
    nb::class_<PyInferenceResult>(m, "InferenceResult")
      .def_ro("outputs", &PyInferenceResult::outputs, "List of NumPy arrays, one per model output.")
      .def_ro("inference_time_ms", &PyInferenceResult::inference_time_ms);
}

void bind_engine_initialize_and_run(nb::class_<kataglyphis::inference::OnnxInferenceEngine> &engine)
{
    using namespace kataglyphis::inference;

    engine
      .def(
        "initialize",
        [](OnnxInferenceEngine &self, const SessionConfig &config) {
            // Copied under the argument's lock: releasing the GIL below also releases that lock.
            const SessionConfig snapshot = config;
            std::expected<void, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.initialize(snapshot);
            }
            if (!result) { raise_onnx("initialize", result.error(), self.last_error()); }
        },
        "config"_a.lock(),
        "Load the model in config. Releases the GIL while the session is created.")
      .def("is_initialized", &OnnxInferenceEngine::is_initialized)
      .def(
        "run_inference",
        [](OnnxInferenceEngine &self, const CpuFloatArray &input, const std::string &input_name) {
            const auto shape = shape_from_array(input);
            const std::span<const float> data(input.data(), input.size());
            std::expected<InferenceResult, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.run_inference(data, shape, input_name);
            }
            if (!result) { raise_onnx("run_inference", result.error()); }
            return make_py_result(std::move(*result));
        },
        "input"_a,
        "input_name"_a = "input",
        "Run inference on a float32 array; shape is taken from the array. Releases the GIL while running.")
      .def(
        "run_inference_multi_input",
        [](OnnxInferenceEngine &self, const nb::dict &inputs) {
            // A cast may suspend the iteration's critical section, so iterate a copy no other thread can shrink.
            const auto snapshot = nb::cast<nb::dict>(inputs.attr("copy")());
            std::vector<std::pair<std::string, TensorData>> converted;
            converted.reserve(snapshot.size());
            for (auto [key, value] : snapshot) {
                auto array = nb::cast<CpuFloatArray>(value);
                TensorData tensor;
                tensor.shape = shape_from_array(array);
                tensor.data.assign(array.data(), array.data() + array.size());
                converted.emplace_back(nb::cast<std::string>(key), std::move(tensor));
            }
            std::expected<InferenceResult, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.run_inference_multi_input(converted);
            }
            if (!result) { raise_onnx("run_inference_multi_input", result.error()); }
            return make_py_result(std::move(*result));
        },
        "inputs"_a,
        "Run inference with a dict mapping input names to float32 arrays.");
}

void bind_engine_queries(nb::class_<kataglyphis::inference::OnnxInferenceEngine> &engine)
{
    using namespace kataglyphis::inference;

    engine.def("get_input_names", &OnnxInferenceEngine::get_input_names)
      .def("get_output_names", &OnnxInferenceEngine::get_output_names)
      .def(
        "get_input_shape",
        [](const OnnxInferenceEngine &self, const std::string &name) {
            auto result = self.get_input_shape(name);
            if (!result) { raise_onnx("get_input_shape", result.error()); }
            return result->dimensions;
        },
        "name"_a)
      .def(
        "get_output_shape",
        [](const OnnxInferenceEngine &self, const std::string &name) {
            auto result = self.get_output_shape(name);
            if (!result) { raise_onnx("get_output_shape", result.error()); }
            return result->dimensions;
        },
        "name"_a)
      .def(
        "get_custom_metadata",
        [](const OnnxInferenceEngine &self, const std::string &key) {
            auto result = self.get_custom_metadata(key);
            if (!result) { raise_onnx("get_custom_metadata", result.error()); }
            return std::move(*result);
        },
        "key"_a,
        "The model's custom metadata value for key, such as kataglyphis.preprocess; empty when absent.")
      .def("provider_error",
        &OnnxInferenceEngine::provider_error,
        "Why the last initialize found its execution provider unavailable; empty otherwise.")
      .def("last_error",
        &OnnxInferenceEngine::last_error,
        "Why the last initialize failed, in ONNX Runtime's words where it gave them; empty after a success.")
      .def("applied_intra_op_num_threads",
        &OnnxInferenceEngine::applied_intra_op_num_threads,
        "The intra-op thread count the session was given; 0 before initialize.")
      .def(
        "end_profiling",
        [](OnnxInferenceEngine &self) {
            std::expected<std::string, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.end_profiling();
            }
            if (!result) { raise_onnx("end_profiling", result.error()); }
            return std::move(*result);
        },
        "Stop the profiling a SessionConfig.profiling_prefix started and return the JSON file it wrote.");
}

void bind_onnx(nb::module_ &m)
{
    using namespace kataglyphis::inference;

    bind_onnx_enums(m);
    bind_session_config(m);
    bind_inference_result(m);

    nb::class_<OnnxInferenceEngine> engine(m, "OnnxInferenceEngine");
    engine.def(nb::init<>());
    bind_engine_initialize_and_run(engine);
    bind_engine_queries(engine);
}

void bind_yolo(nb::module_ &m)
{
    using namespace kataglyphis::detection;

    nb::class_<BoundingBox>(m, "BoundingBox")
      .def(nb::init<>())
      .def_rw("x", &BoundingBox::x, nb::lock_self())
      .def_rw("y", &BoundingBox::y, nb::lock_self())
      .def_rw("width", &BoundingBox::width, nb::lock_self())
      .def_rw("height", &BoundingBox::height, nb::lock_self())
      .def_rw("confidence", &BoundingBox::confidence, nb::lock_self())
      .def_rw("class_id", &BoundingBox::class_id, nb::lock_self())
      .def_rw("class_name", &BoundingBox::class_name, nb::lock_self())
      .def(
        "__repr__",
        [](const BoundingBox &box) {
            return std::format("BoundingBox(x={}, y={}, width={}, height={}, confidence={:.3f}, class='{}')",
              box.x,
              box.y,
              box.width,
              box.height,
              box.confidence,
              box.class_name);
        },
        nb::lock_self());

    nb::class_<DetectionResult>(m, "DetectionResult")
      .def_ro("boxes", &DetectionResult::boxes)
      .def_ro("inference_time_ms", &DetectionResult::inference_time_ms)
      .def_ro("original_width", &DetectionResult::original_width)
      .def_ro("original_height", &DetectionResult::original_height);

    nb::enum_<FramePreprocessMode>(m, "FramePreprocessMode")
      .value("Stretch", FramePreprocessMode::Stretch)
      .value("Letterbox", FramePreprocessMode::Letterbox);

    nb::enum_<YoloOutputLayout>(m, "YoloOutputLayout")
      .value("CenterObjectnessScores", YoloOutputLayout::CenterObjectnessScores)
      .value("CornersScoreClass", YoloOutputLayout::CornersScoreClass)
      .value("CenterScoresByAnchor", YoloOutputLayout::CenterScoresByAnchor)
      .value("Auto", YoloOutputLayout::Auto);

    // Stop the build when a result struct gains a field, so someone decides whether Python sees it.
    [[maybe_unused]] const auto &[box_x, box_y, box_width, box_height, box_confidence, box_class, box_name] =
      BoundingBox{};
    [[maybe_unused]] const auto &[result_boxes, result_ms, result_width, result_height] = DetectionResult{};

    nb::class_<YoloConfig>(m, "YoloConfig")
      .def(nb::init<>())
      .def_rw("model_path", &YoloConfig::model_path, nb::lock_self())
      .def_rw("confidence_threshold", &YoloConfig::confidence_threshold, nb::lock_self())
      .def_rw("nms_threshold", &YoloConfig::nms_threshold, nb::lock_self())
      .def_rw("input_width", &YoloConfig::input_width, nb::lock_self())
      .def_rw("input_height", &YoloConfig::input_height, nb::lock_self())
      .def_rw("num_classes", &YoloConfig::num_classes, nb::lock_self())
      .def_rw("output_layout", &YoloConfig::output_layout, nb::lock_self())
      .def_rw("preprocess_mode", &YoloConfig::preprocess_mode, nb::lock_self())
      .def_rw("execution_provider", &YoloConfig::execution_provider, nb::lock_self())
      .def_rw("device_id", &YoloConfig::device_id, nb::lock_self())
      .def_rw("intra_op_num_threads", &YoloConfig::intra_op_num_threads, nb::lock_self())
      .def_rw("inter_op_num_threads", &YoloConfig::inter_op_num_threads, nb::lock_self())
      .def_rw("labels", &YoloConfig::labels, nb::lock_self());
    // Stops the build when YoloConfig gains a field, so someone decides whether Python sees it.
    [[maybe_unused]] const auto &[yolo_model,
      yolo_confidence,
      yolo_nms,
      yolo_width,
      yolo_height,
      yolo_classes,
      yolo_layout,
      yolo_preprocess,
      yolo_provider,
      yolo_device,
      yolo_intra,
      yolo_inter,
      yolo_labels] = YoloConfig{};

    m.def(
      "preprocess_frame",
      [](const CpuFrameArray &image, std::uint32_t width, std::uint32_t height, FramePreprocessMode mode) {
          const auto frame = frame_from_array(image);
          std::expected<PreprocessedFrame, OnnxError> result;
          {
              nb::gil_scoped_release release;
              result = preprocess_frame(frame, width, height, mode);
          }
          if (!result) { raise_onnx("preprocess_frame", result.error()); }
          return planes_to_numpy(std::move(result->data), width, height);
      },
      "image"_a,
      "width"_a,
      "height"_a,
      "mode"_a = FramePreprocessMode::Stretch,
      "The model input of an RGB or RGBA uint8 HWC frame: 3 x height x width float32 in [0, 1], the ModelANT "
      "contract's "
      "resize. Releases the GIL.");

    nb::class_<YoloDetector>(m, "YoloDetector")
      .def(nb::init<>())
      .def(
        "initialize",
        [](YoloDetector &self, const YoloConfig &config) {
            const YoloConfig snapshot = config;
            std::expected<void, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.initialize(snapshot);
            }
            if (!result) { raise_onnx("YoloDetector.initialize", result.error(), self.last_error()); }
        },
        "config"_a.lock(),
        "Load the model in config. Releases the GIL while the session is created.")
      .def("is_initialized", &YoloDetector::is_initialized)
      .def("output_layout",
        &YoloDetector::output_layout,
        "The layout the detector decodes, resolved from the model when the config said Auto.")
      .def("applied_intra_op_num_threads", &YoloDetector::applied_intra_op_num_threads)
      .def(
        "detect",
        [](YoloDetector &self, const CpuFloatArray &image, std::uint32_t width, std::uint32_t height) {
            const auto [original_width, original_height] = yolo_image_dimensions(image, width, height);
            const std::span<const float> data(image.data(), image.size());
            std::expected<DetectionResult, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.detect(data, original_width, original_height);
            }
            if (!result) { raise_onnx("detect", result.error()); }
            return std::move(*result);
        },
        "image"_a,
        "width"_a = 0,
        "height"_a = 0,
        "Detect in normalized RGB float32 CHW or single-batch NCHW. Width/height describe the original frame. Releases "
        "the GIL.")
      .def(
        "detect_frame",
        [](YoloDetector &self, const CpuFrameArray &image) {
            const auto frame = frame_from_array(image);
            std::expected<DetectionResult, OnnxError> result;
            {
                nb::gil_scoped_release release;
                result = self.detect_frame(frame);
            }
            if (!result) { raise_onnx("detect_frame", result.error()); }
            return std::move(*result);
        },
        "image"_a,
        "Detect in an RGB or RGBA uint8 HWC frame, resized as the config's preprocess_mode says, with boxes in the "
        "frame's pixels. Releases the GIL.")
      .def_static("get_coco_class_name", &YoloDetector::get_coco_class_name, "class_id"_a);
}

#endif// HAS_ONNXRUNTIME

void bind_config(nb::module_ &m)
{
    using namespace kataglyphis::config;

    nb::enum_<ConfigError>(m, "ConfigError")
      .value("FileNotFound", ConfigError::FileNotFound)
      .value("ParseError", ConfigError::ParseError)
      .value("MissingField", ConfigError::MissingField)
      .value("InvalidValue", ConfigError::InvalidValue);

    nb::class_<VideoConfig>(m, "VideoConfig")
      .def(nb::init<>())
      .def_rw("default_width", &VideoConfig::default_width, nb::lock_self())
      .def_rw("default_height", &VideoConfig::default_height, nb::lock_self())
      .def_rw("default_framerate", &VideoConfig::default_framerate, nb::lock_self())
      .def_rw("default_bitrate_kbps", &VideoConfig::default_bitrate_kbps, nb::lock_self());

    nb::class_<TextureConfig>(m, "TextureConfig")
      .def(nb::init<>())
      .def_rw("width", &TextureConfig::width, nb::lock_self())
      .def_rw("height", &TextureConfig::height, nb::lock_self());

    nb::class_<AndroidConfig>(m, "AndroidConfig")
      .def(nb::init<>())
      .def_rw("width", &AndroidConfig::width, nb::lock_self())
      .def_rw("height", &AndroidConfig::height, nb::lock_self())
      .def_rw("fps", &AndroidConfig::fps, nb::lock_self());

    nb::class_<StreamSettingsConfig>(m, "StreamSettingsConfig")
      .def(nb::init<>())
      .def_rw("source", &StreamSettingsConfig::source, nb::lock_self())
      .def_rw("encoder", &StreamSettingsConfig::encoder, nb::lock_self())
      .def_rw("device", &StreamSettingsConfig::device, nb::lock_self())
      .def_rw("camera_id", &StreamSettingsConfig::camera_id, nb::lock_self())
      .def_rw("input_path", &StreamSettingsConfig::input_path, nb::lock_self())
      .def_rw("input_uri", &StreamSettingsConfig::input_uri, nb::lock_self())
      .def_rw("producer_id", &StreamSettingsConfig::producer_id, nb::lock_self());

    // Stop the build when a config struct gains a field, so someone decides whether Python sees it.
    [[maybe_unused]] const auto &[video_width, video_height, video_framerate, video_bitrate] = VideoConfig{};
    [[maybe_unused]] const auto &[texture_width, texture_height] = TextureConfig{};
    [[maybe_unused]] const auto &[android_width, android_height, android_fps] = AndroidConfig{};
    [[maybe_unused]] const auto
      &[stream_source, stream_encoder, stream_device, stream_camera, stream_path, stream_uri, stream_producer] =
        StreamSettingsConfig{};
    [[maybe_unused]] const auto
      &[webrtc_server, webrtc_stun, webrtc_turn, webrtc_video, webrtc_texture, webrtc_android, webrtc_stream] =
        WebRTCConfig{};

    nb::class_<WebRTCConfig>(m, "WebRTCConfig")
      .def(nb::init<>())
      .def_rw("signaling_server_url", &WebRTCConfig::signaling_server_url, nb::lock_self())
      .def_rw("stun_servers", &WebRTCConfig::stun_servers, nb::lock_self())
      .def_rw("turn_servers", &WebRTCConfig::turn_servers, nb::lock_self())
      .def_rw("video", &WebRTCConfig::video, nb::lock_self())
      .def_rw("texture", &WebRTCConfig::texture, nb::lock_self())
      .def_rw("android", &WebRTCConfig::android, nb::lock_self())
      .def_rw("stream", &WebRTCConfig::stream, nb::lock_self());

    m.def(
      "load_webrtc_config",
      [](const std::filesystem::path &config_path) {
          return unwrap_config(load_webrtc_config(config_path), "load_webrtc_config");
      },
      "config_path"_a,
      "Load WebRTC configuration from a JSON file.");
    m.def(
      "parse_webrtc_config",
      [](const std::string &json_content) {
          return unwrap_config(parse_webrtc_config(json_content), "parse_webrtc_config");
      },
      "json_content"_a,
      "Parse WebRTC configuration from a JSON string.");
    m.def("get_default_webrtc_config", &get_default_webrtc_config, "Get the default WebRTC configuration.");
}

namespace text = kataglyphis::text;

// GenAI's own words behind the fixed sentence, where it gave them.
[[noreturn]] void raise_text(const char *context, text::TextGenError error, const std::string &reason = {})
{
    std::string message = std::format("{} failed: {}", context, text::to_string(error));
    if (!reason.empty()) { message += ": " + reason; }
    throw std::runtime_error(message);
}

// Calls Python without letting an exception cross the exception-free core: a failure cancels and is raised afterwards.
struct PythonTextSink
{
    nb::handle callable;
    text::TextGenerator *generator = nullptr;
    PyObject *raised = nullptr;

    void operator()(std::string_view piece)
    {
        const nb::gil_scoped_acquire acquire;
        if (raised != nullptr) { return; }
        PyObject *text_piece = PyUnicode_DecodeUTF8(piece.data(), static_cast<Py_ssize_t>(piece.size()), "replace");
        PyObject *returned = text_piece != nullptr ? PyObject_CallOneArg(callable.ptr(), text_piece) : nullptr;
        Py_XDECREF(text_piece);
        if (returned == nullptr) {
            raised = PyErr_GetRaisedException();
            generator->request_cancel();
        }
        Py_XDECREF(returned);
    }

    void reraise()
    {
        if (raised == nullptr) { return; }
        PyErr_SetRaisedException(raised);
        raised = nullptr;
        throw nb::python_error();
    }
};

void bind_text(nb::module_ &m)
{
    using text::ExecutionProvider;
    using text::FinishReason;
    using text::GenerationOptions;
    using text::GenerationResult;
    using text::TextGenerator;

    // Registered here because bind_text runs first; the detector bindings reuse the same Python type.
    nb::enum_<ExecutionProvider>(m, "ExecutionProvider")
      .value("Cpu", ExecutionProvider::Cpu)
      .value("Cuda", ExecutionProvider::Cuda)
      .value("MigraphX", ExecutionProvider::MigraphX)
      .value("DirectML", ExecutionProvider::DirectML)
      .value("Xnnpack", ExecutionProvider::Xnnpack)
      .value("Dnnl", ExecutionProvider::Dnnl)
      .value("Qnn", ExecutionProvider::Qnn)
      .value("SpacemiT", ExecutionProvider::SpacemiT);
    nb::enum_<FinishReason>(m, "FinishReason")
      .value("STOP", FinishReason::Stop)
      .value("LENGTH", FinishReason::Length)
      .value("CANCELLED", FinishReason::Cancelled);

    nb::class_<GenerationOptions>(m, "GenerationOptions")
      .def(nb::init<>())
      .def_rw("max_new_tokens", &GenerationOptions::max_new_tokens, nb::lock_self())
      .def_rw("temperature", &GenerationOptions::temperature, nb::lock_self())
      .def_rw("top_p", &GenerationOptions::top_p, nb::lock_self())
      .def_rw("top_k", &GenerationOptions::top_k, nb::lock_self())
      .def_rw("seed", &GenerationOptions::seed, nb::lock_self())
      .def_rw("json_schema", &GenerationOptions::json_schema, nb::lock_self())
      .def_rw("stop", &GenerationOptions::stop, nb::lock_self());

    nb::class_<GenerationResult>(m, "GenerationResult")
      .def_ro("text", &GenerationResult::text)
      .def_ro("tokens", &GenerationResult::tokens)
      .def_ro("finish_reason", &GenerationResult::finish_reason)
      .def_ro("prompt_tokens", &GenerationResult::prompt_tokens)
      .def_ro("time_to_first_token_ms", &GenerationResult::time_to_first_token_ms)
      .def_ro("decode_tokens_per_second", &GenerationResult::decode_tokens_per_second);

    nb::class_<TextGenerator>(m, "TextGenerator")
      .def(nb::init<>())
      .def(
        "initialize",
        [](TextGenerator &self, const std::filesystem::path &model_dir, ExecutionProvider provider) {
            std::expected<void, text::TextGenError> result;
            {
                nb::gil_scoped_release release;
                result = self.initialize(model_dir, provider);
            }
            if (!result) { raise_text("initialize", result.error(), self.last_error()); }
        },
        "model_dir"_a,
        "provider"_a = ExecutionProvider::Cpu,
        "Load a GenAI model directory. Releases the GIL while the model loads.")
      .def("is_initialized", &TextGenerator::is_initialized)
      .def("last_error",
        &TextGenerator::last_error,
        "Why the last initialize or generate failed, in GenAI's words; empty after a success.")
      .def(
        "generate",
        [](TextGenerator &self,
          const std::vector<std::pair<std::string, std::string>> &messages,
          const GenerationOptions &options,
          const nb::object &on_text) {
            std::vector<text::ChatMessage> chat;
            chat.reserve(messages.size());
            for (const auto &[role, content] : messages) { chat.push_back({ role, content }); }
            const GenerationOptions snapshot = options;
            PythonTextSink sink{ on_text, &self };
            text::TextCallback forward;
            if (!on_text.is_none()) {
                forward = [&sink](std::string_view piece) { sink(piece); };
            }
            std::expected<GenerationResult, text::TextGenError> result;
            {
                nb::gil_scoped_release release;
                result = self.generate(chat, snapshot, forward);
            }
            sink.reraise();
            if (!result) { raise_text("generate", result.error(), self.last_error()); }
            return std::move(*result);
        },
        "messages"_a,
        "options"_a.lock() = GenerationOptions{},
        "on_text"_a = nb::none(),
        "Generate a reply to (role, content) messages; on_text receives each decoded piece. Releases the GIL.")
      .def("request_cancel",
        &TextGenerator::request_cancel,
        "End a running generate() after its current token; safe from any thread.");
}

}// namespace

NB_MODULE(_core, m)
{
    m.doc() = "Python bindings for the Kataglyphis C++ ONNX inference engine";
    m.attr("__version__") = kataglyphis::inference::MyCalculator{}.version();
    m.attr("HAS_ONNXRUNTIME") = static_cast<bool>(HAS_ONNXRUNTIME);

    nb::class_<kataglyphis::inference::MyCalculator>(m, "MyCalculator")
      .def(nb::init<>())
      .def("add", &kataglyphis::inference::MyCalculator::add, "lhs"_a, "rhs"_a)
      .def("version", &kataglyphis::inference::MyCalculator::version);

    bind_config(m);
    bind_text(m);
#if HAS_ONNXRUNTIME
    // Kept for the process's life, as the module attribute keeps it too; Python owns no reference to release here.
    g_onnx_error = PyErr_NewException("kataglyphis_inference._core.OnnxRuntimeError", PyExc_RuntimeError, nullptr);
    m.attr("OnnxRuntimeError") = nb::borrow(g_onnx_error);
    bind_onnx(m);
    bind_yolo(m);
#endif
}
