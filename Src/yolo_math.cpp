// The detector's maths is OxidANT's (kataglyphis_vision_core); this file hands it the engine's types and names the boxes.
module;

#include "kataglyphis_export.h"
#include "oxidant_bridge/vision.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module kataglyphis.yolo_detector;

import kataglyphis.onnx_inference;
import kataglyphis.gstreamer_pipeline;
import kataglyphis.toml_config;
import kataglyphis.log;

namespace kataglyphis::detection {

namespace {
    namespace bridge = kataglyphis::oxidant::accel::vision;

    // The bridge copies this enum's numbers, so a layout crosses as its value.
    static_assert(static_cast<int>(YoloOutputLayout::CenterObjectnessScores)
                  == static_cast<int>(bridge::Layout::CxcywhObjectnessScores));
    static_assert(
      static_cast<int>(YoloOutputLayout::CornersScoreClass) == static_cast<int>(bridge::Layout::XyxyScoreClass));
    static_assert(static_cast<int>(YoloOutputLayout::CenterScoresByAnchor)
                  == static_cast<int>(bridge::Layout::CxcywhScoresByAnchor));
    static_assert(static_cast<int>(YoloOutputLayout::Auto) == static_cast<int>(bridge::Layout::Unnamed));

    // Ends a call: nothing for a success; a panic in OxidANT left its reason in the log.
    auto checked(bridge::Status status) -> std::expected<void, OnnxError>
    {
        switch (status) {
        case bridge::Status::Ok:
            return {};
        case bridge::Status::InvalidInput:
            return std::unexpected(OnnxError::InvalidInputShape);
        case bridge::Status::InvalidOutput:
            return std::unexpected(OnnxError::InvalidOutputShape);
        case bridge::Status::Failed:
            break;
        }
        log::drain_oxidant();
        return std::unexpected(OnnxError::InferenceFailed);
    }

    auto pixel_format(std::string_view name) -> std::optional<bridge::PixelFormat>
    {
        if (name == "RGB") { return bridge::PixelFormat::Rgb; }
        if (name == "RGBA") { return bridge::PixelFormat::Rgba; }
        return std::nullopt;
    }

    auto class_label(int class_id, const YoloConfig &config) -> std::string
    {
        if (config.labels.empty()) { return std::string(YoloDetector::get_coco_class_name(class_id)); }
        if (class_id >= 0 && std::cmp_less(class_id, config.labels.size())) {
            return config.labels[static_cast<std::size_t>(class_id)];
        }
        return "unknown";
    }

    auto labelled_box(const bridge::Detection &found, const YoloConfig &config) -> BoundingBox
    {
        return { .x = found.x1,
            .y = found.y1,
            .width = found.x2 - found.x1,
            .height = found.y2 - found.y1,
            .confidence = found.score,
            .class_id = found.class_id,
            .class_name = class_label(found.class_id, config) };
    }

    auto decoded(const inference::TensorData &output,
      const YoloConfig &config,
      const FrameMapping &mapping,
      bool one_per_object) -> std::expected<std::vector<BoundingBox>, OnnxError>
    {
        const auto &dims = output.shape.dimensions;
        const bridge::Options options{ .layout = static_cast<bridge::Layout>(config.output_layout),
            .score_threshold = config.confidence_threshold,
            .iou_threshold = config.nms_threshold,
            .class_count = static_cast<std::size_t>(std::max(config.num_classes, 0)),
            .one_per_object = one_per_object };
        const bridge::Mapping fitted{ .scale_x = mapping.scale_x,
            .scale_y = mapping.scale_y,
            .pad_x = mapping.pad_x,
            .pad_y = mapping.pad_y,
            .frame_width = mapping.frame_width,
            .frame_height = mapping.frame_height };
        const auto found =
          bridge::decode({ dims.data(), dims.size() }, { output.data.data(), output.data.size() }, options, fitted);
        if (auto done = checked(found.status); !done) { return std::unexpected(done.error()); }
        std::vector<BoundingBox> boxes;
        boxes.reserve(found.detections.size());
        for (const auto &detection : found.detections) { boxes.push_back(labelled_box(detection, config)); }
        return boxes;
    }
}// namespace

auto layout_from_metadata(std::string_view value) -> std::optional<YoloOutputLayout>
{
    const auto layout =
      bridge::layout_from_metadata({ reinterpret_cast<const std::uint8_t *>(value.data()), value.size() });
    if (layout == bridge::Layout::Unnamed) { return std::nullopt; }
    return static_cast<YoloOutputLayout>(layout);
}

auto decode_detections(const inference::TensorData &output, const YoloConfig &config, const FrameMapping &mapping)
  -> std::expected<std::vector<BoundingBox>, OnnxError>
{ return decoded(output, config, mapping, false); }

auto decode_objects(const inference::TensorData &output, const YoloConfig &config, const FrameMapping &mapping)
  -> std::expected<std::vector<BoundingBox>, OnnxError>
{ return decoded(output, config, mapping, true); }

auto preprocess_frame(const gstreamer::BufferInfo &buffer,
  std::uint32_t width,
  std::uint32_t height,
  FramePreprocessMode mode) -> std::expected<PreprocessedFrame, OnnxError>
{
    PreprocessedFrame result;
    if (auto done = preprocess_frame_into(buffer, width, height, mode, result); !done) {
        return std::unexpected(done.error());
    }
    return result;
}

auto preprocess_frame_into(const gstreamer::BufferInfo &buffer,
  std::uint32_t width,
  std::uint32_t height,
  FramePreprocessMode mode,
  PreprocessedFrame &result) -> std::expected<void, OnnxError>
{
    const auto &meta = buffer.metadata;
    // A frame without caps has neither size nor format: the size is the error to name. The bridge takes no negative stride.
    if (meta.width == 0 || meta.height == 0 || meta.row_stride_bytes < 0) {
        return std::unexpected(OnnxError::InvalidInputShape);
    }
    const auto format = pixel_format(meta.format);
    if (!format) { return std::unexpected(OnnxError::InvalidInputType); }
    if (buffer.data.size() < buffer.size) { return std::unexpected(OnnxError::InvalidInputShape); }
    const bridge::Frame frame{ .data = { reinterpret_cast<const std::uint8_t *>(buffer.data.data()), buffer.size },
        .format = *format,
        .width = meta.width,
        .height = meta.height,
        .row_stride_bytes = static_cast<std::size_t>(meta.row_stride_bytes),
        .plane_offset_bytes = meta.plane_offset_bytes };
    const bridge::Input input{ .width = width, .height = height, .letterbox = mode == FramePreprocessMode::Letterbox };
    const auto needed = bridge::tensor_len(frame, input);
    if (auto done = checked(needed.status); !done) { return done; }
    // A kept buffer keeps its capacity from frame to frame; the bridge writes every value of it.
    result.data.resize(needed.values);
    const auto fitted = bridge::preprocess(frame, input, { result.data.data(), result.data.size() });
    if (auto done = checked(fitted.status); !done) { return done; }
    const auto &mapping = fitted.mapping;
    result.mapping = { .scale_x = mapping.scale_x,
        .scale_y = mapping.scale_y,
        .pad_x = mapping.pad_x,
        .pad_y = mapping.pad_y,
        .frame_width = mapping.frame_width,
        .frame_height = mapping.frame_height };
    return {};
}

auto YoloDetector::get_coco_class_name(int class_id) -> std::string_view
{
    const auto name = bridge::coco_class_name(class_id);
    return name.empty() ? std::string_view("unknown") : std::string_view(name.data(), name.size());
}

}// namespace kataglyphis::detection
