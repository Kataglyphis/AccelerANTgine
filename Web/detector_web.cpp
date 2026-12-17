// The detector's math for JavaScript: RGBA pixels in, the model's input out, its raw output in, boxes out.
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <emscripten/bind.h>
#include <emscripten/val.h>

import kataglyphis.gstreamer_pipeline;
import kataglyphis.onnx_inference;
import kataglyphis.yolo_detector;

namespace detection = kataglyphis::detection;
namespace gstreamer = kataglyphis::gstreamer;
namespace inference = kataglyphis::inference;

namespace {

// An empty string is a success, anything else the OnnxError's name; a view dies with the next call that may allocate.
class DetectorCore
{
  public:
    DetectorCore(std::uint32_t input_width, std::uint32_t input_height)
    {
        config_.input_width = input_width;
        config_.input_height = input_height;
    }

    auto set_output_layout(const std::string &name) -> bool
    {
        const auto layout = detection::layout_from_metadata(name);
        if (layout) { config_.output_layout = *layout; }
        return layout.has_value();
    }

    auto set_thresholds(float confidence, float nms) -> void
    {
        config_.confidence_threshold = confidence;
        config_.nms_threshold = nms;
    }

    auto set_letterbox(bool letterbox) -> void
    {
        config_.preprocess_mode =
          letterbox ? detection::FramePreprocessMode::Letterbox : detection::FramePreprocessMode::Stretch;
    }

    // The RGBA bytes of the next frame, for the caller to fill.
    auto frame(std::uint32_t width, std::uint32_t height) -> emscripten::val
    {
        frame_.data.resize(std::size_t{ width } * height * 4);
        frame_.size = frame_.data.size();
        frame_.metadata.width = width;
        frame_.metadata.height = height;
        frame_.metadata.format = "RGBA";
        return emscripten::val(emscripten::typed_memory_view(
          frame_.data.size(), reinterpret_cast<const std::uint8_t *>(frame_.data.data())));
    }

    auto preprocess() -> std::string
    {
        const auto done = detection::preprocess_frame_into(
          frame_, config_.input_width, config_.input_height, config_.preprocess_mode, input_);
        return done ? std::string{} : std::string(inference::to_string(done.error()));
    }

    // The planar RGB floats of the model's [1, 3, height, width] input.
    [[nodiscard]] auto input() const -> emscripten::val
    { return emscripten::val(emscripten::typed_memory_view(input_.data.size(), input_.data.data())); }

    // The model's raw [1, rows, values] output, for the caller to fill.
    auto output(std::uint32_t rows, std::uint32_t values) -> emscripten::val
    {
        output_.shape.dimensions = { 1, rows, values };
        output_.data.resize(std::size_t{ rows } * values);
        return emscripten::val(emscripten::typed_memory_view(output_.data.size(), output_.data.data()));
    }

    auto decode() -> std::string
    {
        auto boxes = detection::decode_detections(output_, config_, input_.mapping);
        if (!boxes) { return std::string(inference::to_string(boxes.error())); }
        boxes_ = std::move(*boxes);
        return {};
    }

    [[nodiscard]] auto boxes() const -> emscripten::val { return emscripten::val::array(boxes_); }

  private:
    detection::YoloConfig config_;
    gstreamer::BufferInfo frame_;
    detection::PreprocessedFrame input_;
    inference::TensorData output_;
    std::vector<detection::BoundingBox> boxes_;
};

}// namespace

EMSCRIPTEN_BINDINGS(accelerantgine)
{
    emscripten::value_object<detection::BoundingBox>("BoundingBox")
      .field("x", &detection::BoundingBox::x)
      .field("y", &detection::BoundingBox::y)
      .field("width", &detection::BoundingBox::width)
      .field("height", &detection::BoundingBox::height)
      .field("confidence", &detection::BoundingBox::confidence)
      .field("classId", &detection::BoundingBox::class_id)
      .field("className", &detection::BoundingBox::class_name);

    emscripten::class_<DetectorCore>("DetectorCore")
      .constructor<std::uint32_t, std::uint32_t>()
      .function("setOutputLayout", &DetectorCore::set_output_layout)
      .function("setThresholds", &DetectorCore::set_thresholds)
      .function("setLetterbox", &DetectorCore::set_letterbox)
      .function("frame", &DetectorCore::frame)
      .function("preprocess", &DetectorCore::preprocess)
      .function("input", &DetectorCore::input)
      .function("output", &DetectorCore::output)
      .function("decode", &DetectorCore::decode)
      .function("boxes", &DetectorCore::boxes);
}
