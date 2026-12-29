#include "kataglyphis_test_support.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <mutex>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "kCocoClasses.inc"
#include "kInferenceContract.inc"
#include "kShippedInferenceConfig.inc"
#include "kataglyphis_sha256.h"

import nlohmann.json;
import kataglyphis.onnx_inference;
import kataglyphis.gstreamer_pipeline;
import kataglyphis.toml_config;
import kataglyphis.yolo_detector;

#include "gstreamer_test_support.h"

namespace detection = kataglyphis::detection;
namespace gstreamer = kataglyphis::gstreamer;
using kataglyphis::test::TempFile;
using kataglyphis::test::YoloReshapeGeometry;

namespace {

// Two classes, so a row is cx, cy, w, h, objectness, person, bicycle: six rows of seven values.
constexpr YoloReshapeGeometry kTwoClasses{ 2, 7, 6, 7 };

struct Row
{ float cx, cy, w, h, objectness, person, bicycle; };

auto flatten(std::initializer_list<Row> rows) -> std::vector<float>
{
    std::vector<float> data;
    for (const auto &row : rows) {
        data.insert(data.end(), { row.cx, row.cy, row.w, row.h, row.objectness, row.person, row.bicycle });
    }
    return data;
}

struct Corner
{ float x1, y1, x2, y2, score, class_index; };

auto flatten_corners(std::initializer_list<Corner> rows) -> std::vector<float>
{
    std::vector<float> data;
    for (const auto &row : rows) {
        data.insert(data.end(), { row.x1, row.y1, row.x2, row.y2, row.score, row.class_index });
    }
    return data;
}

auto two_class_config(const TempFile &model) -> detection::YoloConfig
{
    detection::YoloConfig config;
    config.model_path = model.path();
    config.input_width = static_cast<std::uint32_t>(kTwoClasses.width);
    config.input_height = static_cast<std::uint32_t>(kTwoClasses.height);
    config.num_classes = 2;
    config.confidence_threshold = 0.5F;
    config.nms_threshold = 0.45F;
    return config;
}

}// namespace

TEST(YoloDetector, CocoClassNamesCoverTheEightyClasses)
{
    EXPECT_EQ(detection::YoloDetector::get_coco_class_name(0), "person");
    EXPECT_EQ(detection::YoloDetector::get_coco_class_name(15), "cat");
    EXPECT_EQ(detection::YoloDetector::get_coco_class_name(16), "dog");
    EXPECT_EQ(detection::YoloDetector::get_coco_class_name(79), "toothbrush");
    for (const int outside : { -1, 80, 1000, INT_MIN, INT_MAX }) {
        EXPECT_EQ(detection::YoloDetector::get_coco_class_name(outside), "unknown") << outside;
    }
}

TEST(YoloDetector, TheBuiltInClassTableIsTheSyncedList)
{
    std::istringstream list{ std::string(kCocoClasses) };
    std::string line;
    int id = 0;
    while (std::getline(list, line)) {
        if (line.ends_with('\r')) { line.pop_back(); }
        EXPECT_EQ(line, detection::YoloDetector::get_coco_class_name(id)) << id;
        ++id;
    }
    EXPECT_EQ(id, 80);
}

TEST(YoloDetector, TheShippedConfigNamesTheModelLayoutAndNoLabels)
{
    const auto parsed = kataglyphis::config::parse_inference_config(std::string(kShippedInferenceConfig));
    ASSERT_TRUE(parsed.has_value());
    const auto config = detection::yolo_config_from(parsed->model);
    ASSERT_TRUE(config.has_value());
    EXPECT_EQ(config->model_path, std::filesystem::path("models/deim_dfine_n_coco.onnx"));
    EXPECT_EQ(config->output_layout, detection::YoloOutputLayout::CornersScoreClass);
    EXPECT_TRUE(config->labels.empty());
    EXPECT_EQ(config->num_classes, 80);
}

TEST(YoloDetector, TheConfiguredOutputLayoutIsReadOrRefused)
{
    const auto layout_of = [](const std::string &value) {
        kataglyphis::config::ModelConfig model;
        model.output_layout = value;
        return detection::yolo_config_from(model);
    };
    EXPECT_EQ(layout_of("auto")->output_layout, detection::YoloOutputLayout::Auto);
    EXPECT_EQ(layout_of("cxcywh_scores_by_anchor")->output_layout, detection::YoloOutputLayout::CenterScoresByAnchor);
    EXPECT_EQ(layout_of("")->output_layout, detection::YoloConfig{}.output_layout);
    const auto refused = layout_of("rows");
    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error(), kataglyphis::config::ConfigError::InvalidValue);
}

TEST(YoloDetector, EveryDetectionBuilderKeepsAPathWithASeparatorInOneValue)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    const std::string clip = "clip ! fakesink name=injected.mp4";
    const auto camera = detection::camera_detection_pipeline_description("/dev/video0 ! 1", 64, 48, 30);
    EXPECT_TRUE(camera.contains("device=\"/dev/video0 ! 1\" ! ")) << camera;
    const auto video = detection::video_detection_pipeline_description(clip, 64, 48);
    EXPECT_TRUE(video.contains("location=\"" + clip + "\" ! ")) << video;
    EXPECT_TRUE(detection::video_detection_pipeline_description("file:///a ! b.mp4", 64, 48)
        .contains("uri=\"file:///a ! b.mp4\" ! "));

    // The whole path through a real parse and a real session, with the model behind the same separator.
    const TempFile model("kataglyphis ! yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    const auto config = two_class_config(model);
    if (kataglyphis::test::missing_gstreamer_element({ "filesrc", "decodebin", "videoscale", "videoconvert" })
          .empty()) {
        EXPECT_TRUE(detection::create_video_detection_pipeline(clip, config, 64, 48).has_value());
    }
    if (kataglyphis::test::missing_gstreamer_element({ "v4l2src" }).empty()) {
        EXPECT_TRUE(detection::create_camera_detection_pipeline("/dev/video0 ! 1", config, 64, 48, 30).has_value());
    }
}

TEST(YoloDetector, TheCameraPipelineKeepsOneFrameBetweenCaptureAndTheDetector)
{
    // A detector slower than the camera must see the newest frame, not a backlog of old ones.
    const auto camera = detection::camera_detection_pipeline_description("/dev/video0", 64, 48, 30);
    EXPECT_TRUE(camera.contains(" ! queue leaky=downstream max-size-buffers=1 max-size-bytes=0 max-size-time=0 ! "))
      << camera;
    EXPECT_TRUE(camera.ends_with("appsink name=detector_sink emit-signals=true sync=false max-buffers=1 drop=true"))
      << camera;
    // A file is read at the detector's pace, so nothing of it may be dropped.
    const auto video = detection::video_detection_pipeline_description("clip.mp4", 64, 48);
    EXPECT_FALSE(video.contains("leaky")) << video;
    EXPECT_FALSE(video.contains("drop=true")) << video;
    // A live RTSP camera asks for the camera's rule: the newest frame, never a backlog.
    const auto live =
      detection::video_detection_pipeline_description("rtsp://cam/1", 64, 48, detection::VideoPace::Live);
    EXPECT_TRUE(live.contains(" ! queue leaky=downstream max-size-buffers=1 max-size-bytes=0 max-size-time=0 ! "))
      << live;
    EXPECT_TRUE(live.ends_with("appsink name=detector_sink emit-signals=true sync=false max-buffers=1 drop=true"))
      << live;
}

namespace {
constexpr auto kSlowDetection = std::chrono::milliseconds(200);
constexpr auto kRunLimit = std::chrono::seconds(20);
constexpr auto kPollEvery = std::chrono::milliseconds(20);
// The live test source's frames: small, so a run costs the model little, at a camera's 30 fps.
constexpr std::uint32_t kLiveWidth = 64;
constexpr std::uint32_t kLiveHeight = 48;
constexpr std::uint32_t kLiveFps = 30;

// How long a run lasts: a live source a few frames past the slow ones, a finite one to its end.
enum class RunUntil : std::uint8_t { AFewMoreFrames, TheEnd };

// One run of a pipeline on `description` whose detection callback takes kSlowDetection for the first `slow` frames.
auto run_slowly(const std::string &description, const TempFile &model, int slow, RunUntil until)
  -> detection::VideoDetectionStats
{
    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description = description;
    detection::VideoDetectorPipeline pipeline;
    EXPECT_TRUE(pipeline.initialize(config).has_value()) << description;
    std::atomic<int> seen{ 0 };
    pipeline.set_detection_callback(
      [&seen, slow](const detection::DetectionResult &, const gstreamer::BufferInfo &) -> void {
          if (seen.fetch_add(1) < slow) { std::this_thread::sleep_for(kSlowDetection); }
      });
    EXPECT_TRUE(pipeline.start().has_value()) << description;
    const auto deadline = std::chrono::steady_clock::now() + kRunLimit;
    // A finite source waits for its end: stopping after a count cut a slow TSan run one frame short.
    while ((until == RunUntil::TheEnd || seen.load() < slow + 3) && !pipeline.has_ended()
           && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPollEvery);
    }
    EXPECT_TRUE(pipeline.stop().has_value());
    return pipeline.stats();
}
}// namespace

TEST(YoloDetector, ASlowDetectorSeesTheNewestFrame)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    if (!kataglyphis::test::missing_gstreamer_element({ "videotestsrc", "queue", "videoconvert", "videoscale" })
          .empty()) {
        GTEST_SKIP() << "the test source or the converters are missing";
    }
    const TempFile model("slow detector", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    // A live camera keeps running while the detector sleeps: the leaky queue drops what it made meanwhile.
    const auto live = run_slowly(
      "videotestsrc is-live=true ! " + detection::camera_detection_pipeline_tail(kLiveWidth, kLiveHeight, kLiveFps),
      model,
      5,
      RunUntil::AFewMoreFrames);
    EXPECT_GE(live.frames, 8U);
    EXPECT_GT(live.dropped, 0U) << "five 200 ms detections at 30 fps leave gaps of several frames";
    EXPECT_EQ(live.errors, 0U);
    EXPECT_GT(live.last_timestamp_ns, live.first_timestamp_ns);
    // A file waits for the detector, so every frame of it arrives.
    const auto file = run_slowly(
      "videotestsrc num-buffers=12 ! video/x-raw,framerate=30/1 ! " + detection::video_detection_pipeline_tail(64, 48),
      model,
      5,
      RunUntil::TheEnd);
    EXPECT_EQ(file.frames, 12U);
    EXPECT_EQ(file.dropped, 0U);
}

// The detection callback runs on the streaming thread: stop() there is refused, request_stop() ends the stream.
TEST(YoloDetector, StopFromInsideACallbackIsRefusedAndRequestStopEndsTheStream)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    if (!kataglyphis::test::missing_gstreamer_element({ "videotestsrc", "queue", "videoconvert" }).empty()) {
        GTEST_SKIP() << "the test source or the converters are missing";
    }
    const TempFile model("stop from a callback", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description =
      "videotestsrc is-live=true ! " + detection::camera_detection_pipeline_tail(kLiveWidth, kLiveHeight, kLiveFps);
    detection::VideoDetectorPipeline pipeline;
    ASSERT_TRUE(pipeline.initialize(config).has_value());
    std::atomic<int> detections{ 0 };
    std::atomic<bool> stop_refused{ false };
    pipeline.set_detection_callback([&](const detection::DetectionResult &, const gstreamer::BufferInfo &) -> void {
        if (detections.fetch_add(1) == 0) {
            stop_refused.store(!pipeline.stop().has_value());
            pipeline.request_stop();
        }
    });
    ASSERT_TRUE(pipeline.start().has_value());
    const auto deadline = std::chrono::steady_clock::now() + kRunLimit;
    while (!pipeline.has_ended() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPollEvery);
    }
    EXPECT_TRUE(pipeline.has_ended()) << "request_stop() did not end the stream";
    EXPECT_TRUE(stop_refused.load()) << "stop() from the detection callback was not refused";
    EXPECT_EQ(detections.load(), 1);
    EXPECT_TRUE(pipeline.stop().has_value());
}

TEST(YoloDetector, DetectBeforeInitializeFails)
{
    detection::YoloDetector detector;
    EXPECT_FALSE(detector.is_initialized());
    const std::vector<float> image(3 * 640 * 640, 0.0F);
    const auto result = detector.detect(image, 640, 640);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), detection::OnnxError::SessionNotInitialized);
}

TEST(YoloDetector, PassesDeviceSelectionToTheInferenceSession)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    auto config = two_class_config(model);
    config.device_id = -1;
    detection::YoloDetector detector;
    const auto result = detector.initialize(config);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), detection::OnnxError::SessionCreationFailed);
    EXPECT_FALSE(detector.is_initialized());
}

TEST(YoloDetector, AMissingModelIsModelLoadFailed)
{
    detection::YoloDetector detector;
    detection::YoloConfig config;
    config.model_path = kataglyphis::test::missing_path("yolo.onnx");
    const auto result = detector.initialize(config);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), detection::OnnxError::ModelLoadFailed);
    EXPECT_FALSE(detector.is_initialized());
}

TEST(YoloDetector, DecodesThresholdsClassesNmsAndScale)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    ASSERT_TRUE(detector.is_initialized());

    const auto rows = flatten({
      { 2, 1, 2, 1, 0.9F, 0.9F, 0.1F },// person 0.81: kept
      { 2.25F, 1, 2, 1, 0.8F, 0.9F, 0.1F },// person 0.72 overlapping the first: suppressed
      { 2, 1, 2, 1, 0.9F, 0.2F, 0.8F },// bicycle 0.72 on the same box: kept, another class
      { 5, 1, 1, 1, 0.4F, 1.0F, 0.0F },// objectness under the threshold: dropped
      { 5, 1, 1, 1, 0.9F, 0.3F, 0.2F },// best class too weak, 0.27: dropped
      { 5.5F, 1, 2, 1, 0.7F, 0.95F, 0.0F },// person 0.665, disjoint: kept
    });

    // The frame is twice as wide and three times as tall as the model input.
    const auto result = detector.detect(rows, 14, 6);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->original_width, 14U);
    EXPECT_EQ(result->original_height, 6U);
    ASSERT_EQ(result->boxes.size(), 3U);

    const auto &first = result->boxes[0];
    EXPECT_EQ(first.class_id, 0);
    EXPECT_EQ(first.class_name, "person");
    EXPECT_NEAR(first.confidence, 0.81F, 1e-5F);
    // Every box lies inside the 7x2 input, so the cut to the frame leaves them as decoded.
    EXPECT_FLOAT_EQ(first.x, (2.0F - 1.0F) * 2.0F);
    EXPECT_FLOAT_EQ(first.y, (1.0F - 0.5F) * 3.0F);
    EXPECT_FLOAT_EQ(first.width, 4.0F);
    EXPECT_FLOAT_EQ(first.height, 3.0F);

    EXPECT_EQ(result->boxes[1].class_name, "bicycle");
    EXPECT_NEAR(result->boxes[1].confidence, 0.72F, 1e-5F);
    EXPECT_EQ(result->boxes[2].class_name, "person");
    EXPECT_NEAR(result->boxes[2].confidence, 0.665F, 1e-5F);
    EXPECT_FLOAT_EQ(result->boxes[2].x, (5.5F - 1.0F) * 2.0F);
}

TEST(YoloDetector, BoxesComeBackSortedByConfidence)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    const auto rows = flatten({
      { 1, 1, 1, 1, 0.6F, 0.9F, 0 },
      { 10, 1, 1, 1, 0.9F, 0.9F, 0 },
      { 20, 1, 1, 1, 0.7F, 0.9F, 0 },
      { 30, 1, 1, 1, 1.0F, 0.9F, 0 },
      { 40, 1, 1, 1, 0.8F, 0.9F, 0 },
      { 50, 1, 1, 1, 0.65F, 0.9F, 0 },
    });
    const auto result = detector.detect(rows, 7, 2);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 6U);
    for (std::size_t i = 1; i < result->boxes.size(); ++i) {
        EXPECT_GE(result->boxes[i - 1].confidence, result->boxes[i].confidence);
    }
}

TEST(YoloDetector, FiveValueRowsUseTheObjectnessAsConfidence)
{
    constexpr YoloReshapeGeometry kNoClasses{ 2, 5, 6, 5 };
    const TempFile model("kataglyphis-yolo5", ".onnx", kataglyphis::test::yolo_reshape_model(kNoClasses));
    detection::YoloDetector detector;
    detection::YoloConfig config;
    config.model_path = model.path();
    config.input_width = 5;
    config.input_height = 2;
    config.confidence_threshold = 0.5F;
    ASSERT_TRUE(detector.initialize(config).has_value());

    std::vector<float> rows(kNoClasses.elements(), 0.0F);
    const std::vector<float> only_row{ 2, 2, 2, 2, 0.6F };
    std::copy(only_row.begin(), only_row.end(), rows.begin());
    const auto result = detector.detect(rows, 5, 2);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 1U);
    EXPECT_FLOAT_EQ(result->boxes[0].confidence, 0.6F);
    EXPECT_EQ(result->boxes[0].class_id, 0);
}

TEST(YoloDetector, CornerRowsDecodeScoreClassAndScale)
{
    // x1, y1, x2, y2, score, class: the DEIM and YOLOv10 layout, six rows of six values.
    constexpr YoloReshapeGeometry kCorners{ 2, 6, 6, 6 };
    const TempFile model("kataglyphis-corners", ".onnx", kataglyphis::test::yolo_reshape_model(kCorners));
    detection::YoloDetector detector;
    detection::YoloConfig config;
    config.model_path = model.path();
    config.input_width = 6;
    config.input_height = 2;
    config.confidence_threshold = 0.5F;
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    ASSERT_TRUE(detector.initialize(config).has_value());

    const auto rows = flatten_corners({
      { 1, 0.5F, 3, 1.5F, 0.9F, 15 },// cat: kept
      { 1, 0.5F, 3, 1.5F, 0.3F, 15 },// under the threshold: dropped
      { 4, 0, 5, 1, 0.7F, 0 },// person: kept
      { 4, 0, 5, 1, 0.6F, 0 },// a second person in the same place: dropped, one object has one box
      { 0, 0, 1, 1, 0.8F, 80 },// no such class: dropped
      { 2, 0, 1, 1, 0.8F, 2 },// x2 before x1: dropped
    });
    // The frame is twice the input's size each way.
    const auto result = detector.detect(rows, 12, 4);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 2U);
    const auto &cat = result->boxes[0];
    EXPECT_EQ(cat.class_id, 15);
    EXPECT_EQ(cat.class_name, "cat");
    EXPECT_FLOAT_EQ(cat.confidence, 0.9F);
    EXPECT_FLOAT_EQ(cat.x, 2.0F);
    EXPECT_FLOAT_EQ(cat.y, 1.0F);
    EXPECT_FLOAT_EQ(cat.width, 4.0F);
    EXPECT_FLOAT_EQ(cat.height, 2.0F);
    EXPECT_EQ(result->boxes[1].class_name, "person");
    EXPECT_FLOAT_EQ(result->boxes[1].confidence, 0.7F);
}

TEST(YoloDetector, BoxesAreCutToTheFrame)
{
    constexpr YoloReshapeGeometry kCorners{ 2, 6, 6, 6 };
    const TempFile model("kataglyphis-corners", ".onnx", kataglyphis::test::yolo_reshape_model(kCorners));
    detection::YoloDetector detector;
    detection::YoloConfig config;
    config.model_path = model.path();
    config.input_width = 6;
    config.input_height = 2;
    config.confidence_threshold = 0.5F;
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    ASSERT_TRUE(detector.initialize(config).has_value());

    const auto rows = flatten_corners({
      { -1, -0.5F, 3, 1, 0.9F, 15 },// starts left of and above the picture
      { 4, 1, 7, 2.5F, 0.8F, 15 },// ends right of and below it
      { 1, 0.5F, 2, 1, 0.7F, 15 },// inside: unchanged
      { 0, 0, 1, 1, 0.1F, 15 },// three rows under the threshold fill the model's six
      { 0, 0, 1, 1, 0.1F, 15 },
      { 0, 0, 1, 1, 0.1F, 15 },
    });
    // The frame is twice the input's size each way.
    const auto result = detector.detect(rows, 12, 4);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 3U);
    const auto expect = [](const detection::BoundingBox &box, float x, float y, float width, float height) {
        EXPECT_FLOAT_EQ(box.x, x);
        EXPECT_FLOAT_EQ(box.y, y);
        EXPECT_FLOAT_EQ(box.width, width);
        EXPECT_FLOAT_EQ(box.height, height);
    };
    expect(result->boxes[0], 0.0F, 0.0F, 6.0F, 2.0F);
    expect(result->boxes[1], 8.0F, 2.0F, 4.0F, 2.0F);
    expect(result->boxes[2], 2.0F, 1.0F, 2.0F, 1.0F);
}

TEST(YoloDetector, AModelThatDoesNotFitTheConfigIsRefusedAtTheStart)
{
    constexpr YoloReshapeGeometry kCorners{ 2, 6, 6, 6 };
    const TempFile corners("kataglyphis-corners", ".onnx", kataglyphis::test::yolo_reshape_model(kCorners));
    detection::YoloConfig config;
    config.model_path = corners.path();
    config.input_width = 6;
    config.input_height = 2;
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(config).has_value());

    // The model fixes 6x2 frames: another size failed every frame, and only there.
    config.input_width = 8;
    EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidInputShape);
    EXPECT_FALSE(detector.is_initialized());

    // Seven values a row cannot be corner rows.
    const TempFile seven("kataglyphis-seven", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    config.model_path = seven.path();
    config.input_width = static_cast<std::uint32_t>(kTwoClasses.width);
    EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidOutputShape);

    // The model names its own layout, the config another: decoding corners as centres gave boxes that looked real.
    const TempFile named("kataglyphis-named",
      ".onnx",
      kataglyphis::test::yolo_reshape_model(kCorners, { { "kataglyphis.output", "xyxy_score_class" } }));
    config.model_path = named.path();
    config.input_width = 6;
    config.output_layout = detection::YoloOutputLayout::CenterObjectnessScores;
    EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidOutputShape);
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    EXPECT_TRUE(detector.initialize(config).has_value());

    // A model without an input named images.
    const TempFile relu("kataglyphis-relu", ".onnx", kataglyphis::test::relu_model());
    config.model_path = relu.path();
    EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidInputShape);
}

TEST(YoloDetector, ShortRowsNeverReadTheNextRowsValues)
{
    // One class score per row while the detector expects eighty: the next row's cx must not become class 1.
    constexpr YoloReshapeGeometry kOneScore{ 2, 6, 6, 6 };
    const TempFile model("kataglyphis-yolo6", ".onnx", kataglyphis::test::yolo_reshape_model(kOneScore));
    detection::YoloDetector detector;
    detection::YoloConfig config;
    config.model_path = model.path();
    config.input_width = 6;
    config.input_height = 2;
    config.confidence_threshold = 0.4F;
    ASSERT_TRUE(detector.initialize(config).has_value());

    std::vector<float> rows(kOneScore.elements(), 0.0F);
    const std::vector<float> first_two{ 3, 3, 2, 2, 0.9F, 0.5F, 0.99F, 0, 0, 0, 0, 0 };
    std::copy(first_two.begin(), first_two.end(), rows.begin());
    const auto result = detector.detect(rows, 6, 2);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 1U);
    EXPECT_EQ(result->boxes[0].class_id, 0);
    EXPECT_NEAR(result->boxes[0].confidence, 0.45F, 1e-5F);
}

TEST(YoloDetector, NonFiniteValuesNeverBecomeBoxes)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInf = std::numeric_limits<float>::infinity();
    const auto rows = flatten({
      { 1, 1, 1, 1, kNaN, 0.9F, 0 },
      { 1, 1, 1, 1, kInf, 0.9F, 0 },
      { kNaN, 1, 1, 1, 0.9F, 0.9F, 0 },
      { 1, 1, kInf, 1, 0.9F, 0.9F, 0 },
      { 1, 1, 1, 1, 0.9F, kNaN, kNaN },
      { 1, 1, 1, -kInf, 0.9F, 0.9F, 0 },
    });
    const auto result = detector.detect(rows, 7, 2);
    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->boxes.empty());
}

TEST(YoloDetector, AWrongSizedImageIsInvalidInputShape)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    const std::vector<float> rows(kTwoClasses.elements() - 1, 0.0F);
    const auto result = detector.detect(rows, 7, 2);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), detection::OnnxError::InvalidInputShape);
}

TEST(YoloDetector, AMovedDetectorStillDetects)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    detection::YoloDetector moved(std::move(detector));
    const auto rows = flatten({ { 3, 1, 2, 2, 0.9F, 0.9F, 0 }, {}, {}, {}, {}, {} });
    const auto result = moved.detect(rows, 7, 2);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->boxes.size(), 1U);
}

TEST(YoloDetectorGStreamer, DecodesAFramePulledFromAppsink)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());

    // RGB rows align to four bytes; white normalises to one in every NCHW channel.
    gstreamer::GStreamerPipeline pipeline;
    ASSERT_TRUE(pipeline
        .create_pipeline_from_string("videotestsrc num-buffers=1 pattern=white "
                                     "! video/x-raw,format=RGB,width=14,height=6,framerate=30/1 "
                                     "! appsink name=sink sync=false")
        .has_value());
    ASSERT_TRUE(pipeline.start().has_value());

    const auto result = detector.detect_from_gstreamer(pipeline, 10000);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->original_width, 14U);
    EXPECT_EQ(result->original_height, 6U);
    ASSERT_EQ(result->boxes.size(), 1U);
    EXPECT_EQ(result->boxes[0].class_name, "person");
    EXPECT_FLOAT_EQ(result->boxes[0].width, 2.0F);
    EXPECT_FLOAT_EQ(result->boxes[0].height, 3.0F);
    EXPECT_TRUE(pipeline.stop().has_value());
}

TEST(YoloDetectorGStreamer, RejectsFramesWithoutVideoGeometry)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("fakesrc", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());

    // fakesrc sends bytes without caps: a float buffer one element short, then a size no float layout fits.
    const auto too_short = (kTwoClasses.elements() - 1) * sizeof(float);
    for (const auto bytes : { too_short, std::size_t{ 7 } }) {
        gstreamer::GStreamerPipeline pipeline;
        ASSERT_TRUE(pipeline
            .create_pipeline_from_string("fakesrc num-buffers=1 filltype=zero sizetype=fixed sizemax="
                                         + std::to_string(bytes) + " ! appsink name=sink sync=false")
            .has_value());
        ASSERT_TRUE(pipeline.start().has_value());
        const auto frame = detector.detect_from_gstreamer(pipeline, 10000);
        ASSERT_FALSE(frame.has_value()) << bytes;
        EXPECT_EQ(frame.error(), detection::OnnxError::InvalidInputShape) << bytes;
        EXPECT_TRUE(pipeline.stop().has_value());
    }
}

TEST(YoloDetectorGStreamer, ALateFrameAndTheEndOfTheStreamHaveCodesOfTheirOwn)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    gstreamer::GStreamerPipeline pipeline;
    ASSERT_TRUE(pipeline
        .create_pipeline_from_string("videotestsrc num-buffers=1 pattern=white "
                                     "! video/x-raw,format=RGB,width=14,height=6,framerate=30/1 "
                                     "! appsink name=sink sync=false")
        .has_value());
    // Not started yet: no frame comes, and none is ruled out.
    EXPECT_EQ(
      kataglyphis::test::error_of(detector.detect_from_gstreamer(pipeline, 50)), detection::OnnxError::FrameTimeout);
    ASSERT_TRUE(pipeline.start().has_value());
    ASSERT_TRUE(detector.detect_from_gstreamer(pipeline, 10000).has_value());
    // The one frame is gone: the next pull is the end, known at once and without a look at the bus.
    EXPECT_EQ(
      kataglyphis::test::error_of(detector.detect_from_gstreamer(pipeline, 10000)), detection::OnnxError::EndOfStream);
    EXPECT_TRUE(pipeline.has_ended());
}

TEST(YoloDetectorGStreamer, APipelineWithoutAppsinkGivesNoInput)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("fakesrc", "fakesink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    gstreamer::GStreamerPipeline pipeline;
    ASSERT_TRUE(pipeline.create_pipeline_from_string("fakesrc num-buffers=1 ! fakesink").has_value());
    const auto result = detector.detect_from_gstreamer(pipeline, 100);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), detection::OnnxError::InputAllocationFailed);
}

// An unplugged camera is a broken stream, told apart from a pipeline without a sink (owner decision).
TEST(YoloDetectorGStreamer, ABrokenStreamIsStreamBroken)
{
    if (!kataglyphis::test::missing_gstreamer_element({ "videotestsrc", "capsfilter", "identity", "appsink" })
          .empty()) {
        GTEST_SKIP() << "the test source or identity is missing";
    }
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(two_class_config(model)).has_value());
    gstreamer::GStreamerPipeline pipeline;
    ASSERT_TRUE(pipeline
        .create_pipeline_from_string("videotestsrc pattern=black "
                                     "! video/x-raw,format=RGB,width=64,height=48,framerate=30/1 "
                                     "! identity name=unplugged error-after=2 ! appsink name=sink sync=false")
        .has_value());
    ASSERT_TRUE(pipeline.start().has_value());
    ASSERT_TRUE(detector.detect_from_gstreamer(pipeline, 10000).has_value());
    EXPECT_EQ(
      kataglyphis::test::error_of(detector.detect_from_gstreamer(pipeline, 10000)), detection::OnnxError::StreamBroken);
    EXPECT_TRUE(pipeline.stop().has_value());
}

// A launch line that does not parse is PipelineParseFailed, no longer the engine's SessionCreationFailed.
TEST(VideoDetectorPipeline, ALaunchLineThatDoesNotParseIsPipelineParseFailed)
{
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description = "no_such_element_anywhere ! appsink name=detector_sink";
    detection::VideoDetectorPipeline pipeline;
    EXPECT_EQ(kataglyphis::test::error_of(pipeline.initialize(config)), detection::OnnxError::PipelineParseFailed);
}

TEST(VideoDetectorPipeline, RunsTheDetectorOnEveryFrame)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    const TempFile profile_prefix("kataglyphis-video-profile", "", "");

    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description =
      "videotestsrc num-buffers=3 pattern=black ! video/x-raw,format=RGB,width=640,height=480,framerate=30/1 "
      "! appsink name=sink sync=false";

    detection::VideoDetectorPipeline pipeline;
    ASSERT_TRUE(pipeline.initialize(config, profile_prefix.path()).has_value());
    EXPECT_FALSE(pipeline.is_running());

    kataglyphis::test::EventCounter frames;
    kataglyphis::test::EventCounter detections;
    std::mutex sizes_mutex;
    std::vector<std::uint32_t> widths;
    pipeline.set_frame_callback([&](const gstreamer::BufferInfo &) { frames.add(); });
    pipeline.set_detection_callback([&](const detection::DetectionResult &result, const gstreamer::BufferInfo &) {
        {
            std::scoped_lock lock(sizes_mutex);
            widths.push_back(result.original_width);
        }
        detections.add();
    });

    ASSERT_TRUE(pipeline.start().has_value());
    EXPECT_TRUE(pipeline.is_running());
    const auto active_profile = pipeline.end_profiling();
    ASSERT_FALSE(active_profile.has_value());
    EXPECT_EQ(active_profile.error(), detection::OnnxError::ProfilingFailed);
    EXPECT_TRUE(frames.wait_for(3, kataglyphis::test::kStreamTimeout));
    EXPECT_TRUE(detections.wait_for(3, kataglyphis::test::kStreamTimeout));
    EXPECT_TRUE(pipeline.stop().has_value());
    EXPECT_FALSE(pipeline.is_running());

    const auto profile = pipeline.end_profiling();
    ASSERT_TRUE(profile.has_value());
    std::ifstream profile_file(*profile);
    ASSERT_TRUE(profile_file.is_open());
    const std::string profile_text{ std::istreambuf_iterator<char>(profile_file), std::istreambuf_iterator<char>() };
    EXPECT_NE(profile_text.find("CPUExecutionProvider"), std::string::npos);
    profile_file.close();
    EXPECT_TRUE(std::filesystem::remove(*profile));
    const auto second_end = pipeline.end_profiling();
    ASSERT_FALSE(second_end.has_value());
    EXPECT_EQ(second_end.error(), detection::OnnxError::ProfilingNotEnabled);

    EXPECT_EQ(frames.count(), 3);
    EXPECT_EQ(detections.count(), 3);
    std::scoped_lock lock(sizes_mutex);
    EXPECT_EQ(widths, (std::vector<std::uint32_t>{ 640, 640, 640 }));
}

TEST(VideoDetectorPipeline, AStreamThatBreaksIsSeenWithoutAFrame)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "identity", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));

    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    // identity fails at its second buffer, as a camera does when it is unplugged.
    config.gstreamer_config.pipeline_description =
      "videotestsrc pattern=black ! video/x-raw,format=RGB,width=640,height=480,framerate=30/1 "
      "! identity name=unplugged error-after=2 ! appsink name=sink sync=false";

    detection::VideoDetectorPipeline pipeline;
    ASSERT_TRUE(pipeline.initialize(config).has_value());
    EXPECT_FALSE(pipeline.has_ended());
    ASSERT_TRUE(pipeline.start().has_value());
    const auto deadline = std::chrono::steady_clock::now() + kataglyphis::test::kStreamTimeout;
    while (!pipeline.has_ended() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    // No callback fires for a frame that never comes; before, the pipeline looked alive for ever.
    EXPECT_TRUE(pipeline.has_ended());
    const auto reason = pipeline.stream_error();
    ASSERT_TRUE(reason.has_value());
    EXPECT_TRUE(reason->starts_with("unplugged: ")) << *reason;
    EXPECT_TRUE(pipeline.stop().has_value());
}

TEST(VideoDetectorPipeline, ReportsUnsupportedFramesThroughTheErrorCallback)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description =
      "videotestsrc num-buffers=2 pattern=black ! video/x-raw,format=GRAY8,width=8,height=4 ! appsink sync=false";
    detection::VideoDetectorPipeline pipeline;
    ASSERT_TRUE(pipeline.initialize(config).has_value());
    kataglyphis::test::EventCounter errors;
    pipeline.set_error_callback([&](detection::OnnxError error) {
        EXPECT_EQ(error, detection::OnnxError::InvalidInputType);
        errors.add();
    });
    ASSERT_TRUE(pipeline.start().has_value());
    EXPECT_TRUE(errors.wait_for(2, kataglyphis::test::kStreamTimeout));
    EXPECT_TRUE(pipeline.stop().has_value());
    EXPECT_EQ(pipeline.last_error(), detection::OnnxError::InvalidInputType);
}

TEST(FramePreprocessing, ReadsPaddedRgbRowsAndNormalisesIntoSeparateChannels)
{
    gstreamer::BufferInfo frame;
    frame.metadata.width = 2;
    frame.metadata.height = 2;
    frame.metadata.format = "RGB";
    frame.metadata.row_stride_bytes = 8;
    frame.metadata.plane_offset_bytes = 3;
    const std::vector<unsigned char> bytes{ 9, 9, 9, 255, 0, 0, 0, 255, 0, 9, 9, 0, 0, 255, 255, 255, 255 };
    for (const auto value : bytes) { frame.data.push_back(static_cast<std::byte>(value)); }
    frame.size = frame.data.size();
    const auto result = detection::preprocess_frame(frame, 2, 2);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->data, (std::vector<float>{ 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1 }));
    frame.metadata.row_stride_bytes = 5;
    EXPECT_EQ(
      kataglyphis::test::error_of(detection::preprocess_frame(frame, 2, 2)), detection::OnnxError::InvalidInputShape);
    frame.metadata.row_stride_bytes = 8;
    frame.size--;
    EXPECT_EQ(
      kataglyphis::test::error_of(detection::preprocess_frame(frame, 2, 2)), detection::OnnxError::InvalidInputShape);
}

TEST(FramePreprocessing, MatchesTheSharedModelAntContract)
{
    const auto contract = nlohmann::json::parse(kInferenceContract, nullptr, false);
    ASSERT_FALSE(contract.is_discarded());
    ASSERT_EQ(contract["schema_version"], 1);
    for (const auto &item : contract["cases"]) {
        SCOPED_TRACE(item["name"].get<std::string>());
        gstreamer::BufferInfo frame;
        frame.metadata.width = item["width"].get<std::uint32_t>();
        frame.metadata.height = item["height"].get<std::uint32_t>();
        frame.metadata.format = item["pixel_format"].get<std::string>();
        frame.metadata.row_stride_bytes = item["row_stride_bytes"].get<std::int64_t>();
        frame.metadata.plane_offset_bytes = item["plane_offset_bytes"].get<std::size_t>();
        for (const auto value : item["data"].get<std::vector<unsigned char>>()) {
            frame.data.push_back(static_cast<std::byte>(value));
        }
        frame.size = frame.data.size();
        const auto mode = item["mode"] == "letterbox" ? detection::FramePreprocessMode::Letterbox
                                                      : detection::FramePreprocessMode::Stretch;
        const auto result = detection::preprocess_frame(
          frame, item["input_width"].get<std::uint32_t>(), item["input_height"].get<std::uint32_t>(), mode);
        ASSERT_TRUE(result.has_value());
        const auto expected = item["expected_nchw"].get<std::vector<float>>();
        ASSERT_EQ(result->data.size(), expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) { EXPECT_NEAR(result->data[i], expected[i], 1e-6F) << i; }
        EXPECT_NEAR(result->mapping.scale_x, item["mapping"]["scale_x"].get<float>(), 1e-6F);
        EXPECT_NEAR(result->mapping.scale_y, item["mapping"]["scale_y"].get<float>(), 1e-6F);
        EXPECT_FLOAT_EQ(result->mapping.pad_x, item["mapping"]["pad_x"].get<float>());
        EXPECT_FLOAT_EQ(result->mapping.pad_y, item["mapping"]["pad_y"].get<float>());
        EXPECT_EQ(result->mapping.frame_width, frame.metadata.width);
        EXPECT_EQ(result->mapping.frame_height, frame.metadata.height);
    }
}

namespace {

// A contract case's expected detections in order: class, score and x1, y1, x2, y2 within the tolerances.
void expect_contract_boxes(const std::vector<detection::BoundingBox> &found,
  const nlohmann::json &expected,
  double score_tolerance,
  double coordinate_tolerance)
{
    ASSERT_EQ(found.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto &box = found[i];
        EXPECT_EQ(box.class_id, expected[i]["class"].get<int>()) << i;
        EXPECT_NEAR(box.confidence, expected[i]["score"].get<double>(), score_tolerance) << i;
        // The contract's box is x1, y1, x2, y2; this one is the near corner and a size.
        const std::array<double, 4> corners{
            box.x, box.y, static_cast<double>(box.x) + box.width, static_cast<double>(box.y) + box.height
        };
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            EXPECT_NEAR(corners[corner], expected[i]["box"][corner].get<double>(), coordinate_tolerance)
              << i << " corner " << corner;
        }
    }
}

// JSON has no NaN and no infinity, so the contract spells them as strings that strtof reads.
auto contract_number(const nlohmann::json &value) -> float
{
    if (!value.is_string()) { return value.get<float>(); }
    const auto text = value.get<std::string>();
    char *end = nullptr;
    const float number = std::strtof(text.c_str(), &end);
    EXPECT_TRUE(!text.empty() && end == text.c_str() + text.size()) << text;
    return number;
}

}// namespace

TEST(YoloDecoder, MatchesTheDecodeCasesOfTheSharedModelAntContract)
{
    const auto contract = nlohmann::json::parse(kInferenceContract, nullptr, false);
    ASSERT_FALSE(contract.is_discarded());
    ASSERT_EQ(contract["schema_version"], 1);
    ASSERT_TRUE(contract.contains("decode"));
    const auto &decode = contract["decode"];
    // Corner rows compared in row order are all this test implements; another layout or order needs its own.
    ASSERT_EQ(detection::layout_from_metadata(decode["layout"].get<std::string>()),
      detection::YoloOutputLayout::CornersScoreClass);
    ASSERT_EQ(decode["order"], "row");
    detection::YoloConfig config;
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    // The cases are written for the class count the decoder checks a row's class against.
    ASSERT_EQ(config.num_classes, contract["output"]["class_range"][1].get<int>() + 1);
    const auto columns = contract["output"]["columns"].size();
    const auto score_tolerance = decode["score_tolerance"].get<double>();
    const auto coordinate_tolerance = decode["coordinate_tolerance"].get<double>();
    ASSERT_FALSE(decode["cases"].empty());
    for (const auto &item : decode["cases"]) {
        SCOPED_TRACE(item["name"].get<std::string>());
        config.confidence_threshold = item["score_threshold"].get<float>();
        config.input_width = item["input_width"].get<std::uint32_t>();
        config.input_height = item["input_height"].get<std::uint32_t>();
        const detection::FrameMapping mapping{ item["mapping"]["scale_x"].get<float>(),
            item["mapping"]["scale_y"].get<float>(),
            item["mapping"]["pad_x"].get<float>(),
            item["mapping"]["pad_y"].get<float>(),
            item["width"].get<std::uint32_t>(),
            item["height"].get<std::uint32_t>() };
        kataglyphis::inference::TensorData tensor;
        tensor.shape.dimensions = { 1, item["rows"].size(), columns };
        for (const auto &row : item["rows"]) {
            ASSERT_EQ(row.size(), columns);
            for (const auto &value : row) { tensor.data.push_back(contract_number(value)); }
        }
        const auto found = detection::decode_detections(tensor, config, mapping);
        ASSERT_TRUE(found.has_value());
        expect_contract_boxes(*found, item["expected"], score_tolerance, coordinate_tolerance);
    }
}

// ModelANT's raw heads (owner D6, ANTfrastructure CON288 (e)): scored, suppressed and mapped, in score order.
TEST(YoloDecoder, MatchesTheRawHeadCasesOfTheSharedModelAntContract)
{
    const auto contract = nlohmann::json::parse(kInferenceContract, nullptr, false);
    ASSERT_FALSE(contract.is_discarded());
    ASSERT_TRUE(contract.contains("raw_decode"));
    const auto &raw = contract["raw_decode"];
    ASSERT_EQ(raw["order"], "score");
    detection::YoloConfig config;
    ASSERT_FLOAT_EQ(config.nms_threshold, raw["iou_threshold"].get<float>());
    ASSERT_FALSE(raw["cases"].empty());
    for (const auto &item : raw["cases"]) {
        SCOPED_TRACE(item["name"].get<std::string>());
        const auto layout = detection::layout_from_metadata(item["layout"].get<std::string>());
        ASSERT_TRUE(layout.has_value());
        config.output_layout = *layout;
        const auto &output = item["output"];
        const auto rows = output.size();
        const auto columns = output[0].size();
        // The anchor layout's rows are its channels: four box values, then one per class.
        config.num_classes =
          static_cast<int>(*layout == detection::YoloOutputLayout::CenterScoresByAnchor ? rows - 4 : columns - 5);
        config.confidence_threshold = item["score_threshold"].get<float>();
        config.input_width = item["input_width"].get<std::uint32_t>();
        config.input_height = item["input_height"].get<std::uint32_t>();
        const detection::FrameMapping mapping{ item["mapping"]["scale_x"].get<float>(),
            item["mapping"]["scale_y"].get<float>(),
            item["mapping"]["pad_x"].get<float>(),
            item["mapping"]["pad_y"].get<float>(),
            item["width"].get<std::uint32_t>(),
            item["height"].get<std::uint32_t>() };
        kataglyphis::inference::TensorData tensor;
        tensor.shape.dimensions = { 1, rows, columns };
        for (const auto &row : output) {
            for (const auto &value : row) { tensor.data.push_back(value.get<float>()); }
        }
        const auto found = detection::decode_detections(tensor, config, mapping);
        ASSERT_TRUE(found.has_value());
        expect_contract_boxes(
          *found, item["expected"], raw["score_tolerance"].get<double>(), raw["coordinate_tolerance"].get<double>());
    }
}

// ModelANT's full-size frames (ANTfrastructure CON288 (e)): the production tensor bit for bit, by samples and digest.
TEST(FramePreprocessing, MatchesTheFullSizeFramesOfTheSharedModelAntContract)
{
    static_assert(std::endian::native == std::endian::little, "the digest is over little-endian float bytes");
    const auto contract = nlohmann::json::parse(kInferenceContract, nullptr, false);
    ASSERT_FALSE(contract.is_discarded());
    ASSERT_TRUE(contract.contains("digest_cases"));
    for (const auto &item : contract["digest_cases"]["cases"]) {
        SCOPED_TRACE(item["name"].get<std::string>());
        const auto width = item["width"].get<std::size_t>();
        const auto height = item["height"].get<std::size_t>();
        const auto channels = item["pixel_format"].get<std::string>().size();
        const auto stride = item["row_stride_bytes"].get<std::size_t>();
        const auto offset = item["plane_offset_bytes"].get<std::size_t>();
        gstreamer::BufferInfo frame;
        frame.metadata.width = static_cast<std::uint32_t>(width);
        frame.metadata.height = static_cast<std::uint32_t>(height);
        frame.metadata.format = item["pixel_format"].get<std::string>();
        frame.metadata.row_stride_bytes = static_cast<std::int64_t>(stride);
        frame.metadata.plane_offset_bytes = offset;
        // digest_cases.frame: each byte from x, y and the channel, 171 in every padding and offset byte.
        frame.data.assign(offset + (stride * height), std::byte{ 171 });
        for (std::size_t y = 0; y < height; ++y) {
            for (std::size_t x = 0; x < width; ++x) {
                for (std::size_t c = 0; c < channels; ++c) {
                    frame.data[offset + (y * stride) + (x * channels) + c] =
                      static_cast<std::byte>(((7 * x) + (13 * y) + (61 * c)) % 256);
                }
            }
        }
        frame.size = frame.data.size();
        const auto mode = item["mode"] == "letterbox" ? detection::FramePreprocessMode::Letterbox
                                                      : detection::FramePreprocessMode::Stretch;
        const auto input_width = item["input_width"].get<std::uint32_t>();
        const auto input_height = item["input_height"].get<std::uint32_t>();
        const auto result = detection::preprocess_frame(frame, input_width, input_height, mode);
        ASSERT_TRUE(result.has_value());
        for (const auto &sample : item["samples"]) {
            const auto at = (sample[0].get<std::size_t>() * input_width * input_height)
                            + (sample[1].get<std::size_t>() * input_width) + sample[2].get<std::size_t>();
            EXPECT_EQ(
              std::bit_cast<std::uint32_t>(result->data.at(at)), std::bit_cast<std::uint32_t>(sample[3].get<float>()))
              << sample.dump();
        }
        const std::span<const unsigned char> bytes(
          reinterpret_cast<const unsigned char *>(result->data.data()), result->data.size() * sizeof(float));
        EXPECT_EQ(kataglyphis::test::sha256_hex(bytes), item["expected_sha256"].get<std::string>());
    }
}

TEST(TestSupport, Sha256GivesTheFipsExampleDigest)
{
    const std::string abc = "abc";
    EXPECT_EQ(kataglyphis::test::sha256_hex(std::span(reinterpret_cast<const unsigned char *>(abc.data()), abc.size())),
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(kataglyphis::test::sha256_hex({}), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

namespace {
// One frame into the kept buffer and into a fresh one, which must agree.
void expect_kept_matches_fresh(const gstreamer::BufferInfo &frame,
  std::uint32_t size,
  detection::FramePreprocessMode mode,
  detection::PreprocessedFrame &kept)
{
    ASSERT_TRUE(detection::preprocess_frame_into(frame, size, size, mode, kept).has_value());
    const auto fresh = detection::preprocess_frame(frame, size, size, mode);
    ASSERT_TRUE(fresh.has_value());
    EXPECT_EQ(kept.data, fresh->data) << size;
    EXPECT_FLOAT_EQ(kept.mapping.pad_y, fresh->mapping.pad_y) << size;
}
}// namespace

// The video pipeline keeps one buffer: after a letterbox, a stretch and a smaller input it must hold what a fresh one does.
TEST(FramePreprocessing, AKeptBufferHoldsWhatAFreshOneDoes)
{
    gstreamer::BufferInfo frame;
    frame.metadata.width = 3;
    frame.metadata.height = 2;
    frame.metadata.format = "RGB";
    for (int value = 0; value < 18; ++value) { frame.data.push_back(static_cast<std::byte>(value * 13)); }
    frame.size = frame.data.size();
    detection::PreprocessedFrame kept;
    using Mode = detection::FramePreprocessMode;
    expect_kept_matches_fresh(frame, 8, Mode::Letterbox, kept);
    expect_kept_matches_fresh(frame, 8, Mode::Stretch, kept);
    expect_kept_matches_fresh(frame, 4, Mode::Letterbox, kept);
    expect_kept_matches_fresh(frame, 6, Mode::Stretch, kept);
}

TEST(FramePreprocessing, LetterboxesRgbaAndReturnsTheActualPixelMapping)
{
    gstreamer::BufferInfo frame;
    frame.metadata.width = 2;
    frame.metadata.height = 1;
    frame.metadata.format = "RGBA";
    const std::vector<unsigned char> bytes{ 255, 0, 0, 0, 0, 255, 0, 17 };
    for (const auto value : bytes) { frame.data.push_back(static_cast<std::byte>(value)); }
    frame.size = frame.data.size();
    const auto result = detection::preprocess_frame(frame, 4, 4, detection::FramePreprocessMode::Letterbox);
    ASSERT_TRUE(result.has_value());
    EXPECT_FLOAT_EQ(result->mapping.scale_x, 2.0F);
    EXPECT_FLOAT_EQ(result->mapping.scale_y, 2.0F);
    EXPECT_FLOAT_EQ(result->mapping.pad_y, 1.0F);
    EXPECT_FLOAT_EQ(result->data[0], 114.0F / 255.0F);
    EXPECT_FLOAT_EQ(result->data[4], 1.0F);
    EXPECT_FLOAT_EQ(result->data[5], 1.0F);
    EXPECT_FLOAT_EQ(result->data[6], 0.0F);
    EXPECT_FLOAT_EQ(result->data[16 + 6], 1.0F);
    EXPECT_FLOAT_EQ(result->data[32 + 4], 0.0F);
    frame.metadata.format = "GRAY8";
    EXPECT_EQ(
      kataglyphis::test::error_of(detection::preprocess_frame(frame, 4, 4)), detection::OnnxError::InvalidInputType);
}

TEST(VideoDetectorPipeline, AMovedPipelineStillRunsTheDetector)
{
    KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS("videotestsrc", "capsfilter", "appsink");
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    detection::VideoDetectionConfig config;
    config.yolo_config = two_class_config(model);
    config.gstreamer_config.pipeline_description =
      "videotestsrc num-buffers=2 pattern=black ! video/x-raw,format=RGBA,width=6,height=7,framerate=30/1 "
      "! appsink name=sink sync=false";

    // The factories hand their pipeline out by move, so the frame path must not hold on to the original object.
    detection::VideoDetectorPipeline original;
    ASSERT_TRUE(original.initialize(config).has_value());
    detection::VideoDetectorPipeline moved(std::move(original));

    kataglyphis::test::EventCounter detections;
    moved.set_detection_callback(
      [&](const detection::DetectionResult &, const gstreamer::BufferInfo &) { detections.add(); });
    ASSERT_TRUE(moved.start().has_value());
    EXPECT_TRUE(detections.wait_for(2, kataglyphis::test::kStreamTimeout));
    EXPECT_TRUE(moved.stop().has_value());
}

TEST(VideoDetectorPipeline, FactoriesFailOnAMissingModel)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    const auto missing = kataglyphis::test::missing_path("yolo.onnx");

    const auto video = detection::create_video_detection_pipeline("clip.mp4", missing, 64, 48);
    ASSERT_FALSE(video.has_value());
    EXPECT_EQ(video.error(), detection::OnnxError::ModelLoadFailed);

    const auto camera = detection::create_camera_detection_pipeline("/dev/video0", missing, 64, 48, 30);
    ASSERT_FALSE(camera.has_value());
    EXPECT_EQ(camera.error(), detection::OnnxError::ModelLoadFailed);
}

TEST(VideoDetectorPipeline, AFactoryWithOnlyAPathTakesTheLayoutTheModelNames)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    if (!kataglyphis::test::missing_gstreamer_element({ "filesrc", "decodebin", "videoscale", "videoconvert" })
          .empty()) {
        GTEST_SKIP() << "this GStreamer cannot parse the video pipeline";
    }
    // The default input size, 640 x 640, as rows of six values.
    constexpr YoloReshapeGeometry kDefaultInput{ 640, 640, 204800, 6 };
    const TempFile corners("kataglyphis-corners",
      ".onnx",
      kataglyphis::test::yolo_reshape_model(kDefaultInput, { { "kataglyphis.output", "xyxy_score_class" } }));
    // The legacy default refuses this model, which is what the path-only factories did with the shipped one.
    detection::YoloConfig legacy;
    legacy.model_path = corners.path();
    EXPECT_EQ(kataglyphis::test::error_of(detection::create_video_detection_pipeline("clip.mp4", legacy, 64, 48)),
      detection::OnnxError::InvalidOutputShape);
    EXPECT_TRUE(detection::create_video_detection_pipeline("clip.mp4", corners.path(), 64, 48).has_value());
    // A model that names no layout is read as the legacy default, as before.
    const TempFile unnamed("kataglyphis-unnamed", ".onnx", kataglyphis::test::yolo_reshape_model(kDefaultInput));
    EXPECT_TRUE(detection::create_video_detection_pipeline("clip.mp4", unnamed.path(), 64, 48).has_value());
    if (kataglyphis::test::missing_gstreamer_element({ "v4l2src" }).empty()) {
        EXPECT_TRUE(detection::create_camera_detection_pipeline("/dev/video0", corners.path(), 64, 48, 30).has_value());
    }
}

TEST(VideoDetectorPipeline, FactoriesForwardTheSelectedDeviceConfiguration)
{
    ASSERT_TRUE(gstreamer::GStreamerPipeline::initialize_gstreamer().has_value());
    const TempFile model("kataglyphis-yolo", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    auto config = two_class_config(model);
    config.device_id = -1;

    const auto video = detection::create_video_detection_pipeline("clip.mp4", config, 64, 48);
    ASSERT_FALSE(video.has_value());
    EXPECT_EQ(video.error(), detection::OnnxError::SessionCreationFailed);
    const auto camera = detection::create_camera_detection_pipeline("/dev/video0", config, 64, 48, 30);
    ASSERT_FALSE(camera.has_value());
    EXPECT_EQ(camera.error(), detection::OnnxError::SessionCreationFailed);
}

namespace {

// YOLOv8/YOLO11 columns: row c of the [1, 4 + classes, anchors] tensor holds value c of every anchor.
auto anchor_tensor(std::size_t classes, const std::vector<std::vector<float>> &anchors)
  -> kataglyphis::inference::TensorData
{
    kataglyphis::inference::TensorData tensor;
    const std::size_t channels = 4 + classes;
    tensor.shape.dimensions = { 1, channels, anchors.size() };
    tensor.data.assign(channels * anchors.size(), 0.0F);
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        for (std::size_t c = 0; c < channels; ++c) { tensor.data[c * anchors.size() + i] = anchors[i][c]; }
    }
    return tensor;
}

auto anchor_config(int classes) -> detection::YoloConfig
{
    detection::YoloConfig config;
    config.output_layout = detection::YoloOutputLayout::CenterScoresByAnchor;
    config.num_classes = classes;
    config.confidence_threshold = 0.5F;
    return config;
}

// A frame the model input fills: scale one, no padding.
auto frame_of(std::uint32_t width, std::uint32_t height) -> detection::FrameMapping
{ return { .frame_width = width, .frame_height = height }; }

}// namespace

TEST(YoloDecoder, DecodesYolov8AnchorColumns)
{
    const auto tensor = anchor_tensor(3,
      {
        { 10, 20, 4, 6, 0.1F, 0.9F, 0.2F },// class 1 at 0.9: kept
        { 10.5F, 20, 4, 6, 0.1F, 0.8F, 0.2F },// the same box again: suppressed
        { 50, 50, 2, 2, 0.3F, 0.4F, 0.2F },// best score 0.4: dropped
        { 30, 5, 2, 4, 0.0F, 0.0F, 0.7F },// class 2 at 0.7: kept
      });
    const detection::FrameMapping half{ 0.5F, 0.5F, 0.0F, 0.0F, 200, 200 };
    const auto boxes = detection::decode_detections(tensor, anchor_config(3), half);
    ASSERT_TRUE(boxes.has_value());
    ASSERT_EQ(boxes->size(), 2U);
    EXPECT_EQ((*boxes)[0].class_id, 1);
    EXPECT_FLOAT_EQ((*boxes)[0].confidence, 0.9F);
    EXPECT_FLOAT_EQ((*boxes)[0].x, (10.0F - 2.0F) * 2.0F);
    EXPECT_FLOAT_EQ((*boxes)[0].y, (20.0F - 3.0F) * 2.0F);
    EXPECT_FLOAT_EQ((*boxes)[0].width, 8.0F);
    EXPECT_FLOAT_EQ((*boxes)[0].height, 12.0F);
    EXPECT_EQ((*boxes)[1].class_id, 2);
    EXPECT_FLOAT_EQ((*boxes)[1].confidence, 0.7F);
}

TEST(YoloDecoder, AShapeTheLayoutCannotReadIsInvalidOutputShape)
{
    const auto identity = frame_of(64, 64);
    // Three classes configured, two in the tensor: the class rows would read the next anchor's values.
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(
                anchor_tensor(2, { { 1, 1, 1, 1, 0.9F, 0.1F } }), anchor_config(3), identity)),
      detection::OnnxError::InvalidOutputShape);
    // One class too many in the tensor: its scores would be dropped, so the shape is refused too.
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(
                anchor_tensor(3, { { 1, 1, 1, 1, 0.9F, 0.1F, 0.1F } }), anchor_config(2), identity)),
      detection::OnnxError::InvalidOutputShape);
    auto batched = anchor_tensor(3, { { 1, 1, 1, 1, 0.9F, 0.1F, 0.1F } });
    batched.shape.dimensions = { 2, 7, 1 };
    batched.data.resize(14, 0.0F);
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(batched, anchor_config(3), identity)),
      detection::OnnxError::InvalidOutputShape);
    auto short_data = anchor_tensor(3, { { 1, 1, 1, 1, 0.9F, 0.1F, 0.1F } });
    short_data.data.pop_back();
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(short_data, anchor_config(3), identity)),
      detection::OnnxError::InvalidOutputShape);
    auto corners = anchor_config(3);
    corners.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    kataglyphis::inference::TensorData five_wide{ std::vector<float>(10, 0.0F), { { 1, 2, 5 } } };
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(five_wide, corners, identity)),
      detection::OnnxError::InvalidOutputShape);
    auto unresolved = anchor_config(3);
    unresolved.output_layout = detection::YoloOutputLayout::Auto;
    EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(five_wide, unresolved, identity)),
      detection::OnnxError::InvalidOutputShape);
}

TEST(YoloDecoder, RawHeadBoxesAreCutToTheFrameAfterSuppression)
{
    const auto frame = frame_of(64, 64);
    const auto expect = [](const detection::BoundingBox &box, float x, float y, float width, float height) {
        EXPECT_FLOAT_EQ(box.x, x);
        EXPECT_FLOAT_EQ(box.y, y);
        EXPECT_FLOAT_EQ(box.width, width);
        EXPECT_FLOAT_EQ(box.height, height);
    };
    // Uncut the two overlap at IoU 3/7 and both stay; cut first they would be one sliver and one would be suppressed.
    const auto slivers = detection::decode_detections(
      anchor_tensor(1, { { -10, 5, 30, 10, 0.9F }, { -30, 5, 70, 10, 0.8F } }), anchor_config(1), frame);
    ASSERT_TRUE(slivers.has_value());
    ASSERT_EQ(slivers->size(), 2U);
    expect((*slivers)[0], 0.0F, 0.0F, 5.0F, 10.0F);
    expect((*slivers)[1], 0.0F, 0.0F, 5.0F, 10.0F);

    // A YOLOv5 row past the right and the bottom edge.
    detection::YoloConfig rows;
    rows.num_classes = 1;
    rows.confidence_threshold = 0.5F;
    const kataglyphis::inference::TensorData past_the_far_corner{ { 60, 60, 20, 20, 0.9F, 0.9F }, { { 1, 1, 6 } } };
    const auto cut = detection::decode_detections(past_the_far_corner, rows, frame);
    ASSERT_TRUE(cut.has_value());
    ASSERT_EQ(cut->size(), 1U);
    expect((*cut)[0], 50.0F, 50.0F, 14.0F, 14.0F);
}

TEST(YoloDecoder, OneBoxPerObjectIsAStepAfterTheDecode)
{
    // Two cats, and a second box on the first.
    const kataglyphis::inference::TensorData rows{
        flatten_corners(
          { { 0, 495, 822, 959, 0.93F, 15 }, { 376, 502, 819, 958, 0.33F, 15 }, { 64, 75, 547, 761, 0.52F, 15 } }),
        { { 1, 3, 6 } }
    };
    detection::YoloConfig config;
    config.output_layout = detection::YoloOutputLayout::CornersScoreClass;
    const auto every_row = detection::decode_detections(rows, config, frame_of(900, 967));
    ASSERT_TRUE(every_row.has_value());
    EXPECT_EQ(every_row->size(), 3U);
    const auto cats = detection::decode_objects(rows, config, frame_of(900, 967));
    ASSERT_TRUE(cats.has_value());
    ASSERT_EQ(cats->size(), 2U);
    EXPECT_FLOAT_EQ((*cats)[0].confidence, 0.93F);
    EXPECT_FLOAT_EQ((*cats)[1].confidence, 0.52F);
}

TEST(YoloDecoder, AMappingWithoutAFrameIsInvalidInputShape)
{
    // The frame is where the boxes are cut, so a mapping that names none is refused before any row is read.
    const auto tensor = anchor_tensor(1, { { 5, 5, 2, 2, 0.9F } });
    // Four floats are a mapping written without the frame: scale and padding alone.
    const detection::FrameMapping no_frame{ 0.5F, 0.5F, 0.0F, 0.0F };
    for (const auto &mapping : { detection::FrameMapping{}, no_frame, frame_of(64, 0), frame_of(0, 64) }) {
        EXPECT_EQ(kataglyphis::test::error_of(detection::decode_detections(tensor, anchor_config(1), mapping)),
          detection::OnnxError::InvalidInputShape);
    }
    EXPECT_TRUE(detection::decode_detections(tensor, anchor_config(1), frame_of(64, 64)).has_value());
}

TEST(YoloDecoder, ClassNamesComeFromTheConfiguredLabels)
{
    auto config = anchor_config(2);
    config.labels = { "tabby", "tom" };
    const auto boxes = detection::decode_detections(
      anchor_tensor(2, { { 5, 5, 2, 2, 0.1F, 0.9F }, { 20, 20, 2, 2, 0.8F, 0.1F } }), config, frame_of(64, 64));
    ASSERT_TRUE(boxes.has_value());
    ASSERT_EQ(boxes->size(), 2U);
    EXPECT_EQ((*boxes)[0].class_name, "tom");
    EXPECT_EQ((*boxes)[1].class_name, "tabby");
    config.labels = { "tabby" };
    const auto beyond =
      detection::decode_detections(anchor_tensor(2, { { 5, 5, 2, 2, 0.1F, 0.9F } }), config, frame_of(64, 64));
    ASSERT_TRUE(beyond.has_value());
    ASSERT_EQ(beyond->size(), 1U);
    EXPECT_EQ((*beyond)[0].class_name, "unknown");
}

TEST(YoloDetector, TheModelsMetadataPicksTheLayoutWhenAsked)
{
    EXPECT_EQ(detection::layout_from_metadata("xyxy_score_class"), detection::YoloOutputLayout::CornersScoreClass);
    EXPECT_EQ(
      detection::layout_from_metadata("cxcywh_objectness_scores"), detection::YoloOutputLayout::CenterObjectnessScores);
    EXPECT_EQ(
      detection::layout_from_metadata("cxcywh_scores_by_anchor"), detection::YoloOutputLayout::CenterScoresByAnchor);
    EXPECT_FALSE(detection::layout_from_metadata("").has_value());

    // kTwoClasses' [1, 6, 7] reads as six channels of seven anchors: four box values and two classes.
    const TempFile model("kataglyphis-yolov8",
      ".onnx",
      kataglyphis::test::yolo_reshape_model(kTwoClasses, { { "kataglyphis.output", "cxcywh_scores_by_anchor" } }));
    auto config = two_class_config(model);
    config.output_layout = detection::YoloOutputLayout::Auto;
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(config).has_value());
    EXPECT_EQ(detector.output_layout(), detection::YoloOutputLayout::CenterScoresByAnchor);
    std::vector<float> columns(kTwoClasses.elements(), 0.0F);
    for (const auto &[channel, value] : std::initializer_list<std::pair<std::size_t, float>>{
           { 0, 3.0F }, { 1, 1.0F }, { 2, 2.0F }, { 3, 2.0F }, { 5, 0.9F } }) {
        columns[channel * 7] = value;
    }
    const auto result = detector.detect(columns, 7, 2);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->boxes.size(), 1U);
    EXPECT_EQ(result->boxes[0].class_name, "bicycle");
    EXPECT_FLOAT_EQ(result->boxes[0].x, 2.0F);
}

TEST(YoloDetector, AutoWithoutAKnownLayoutFailsInitialize)
{
    for (const auto &metadata : { kataglyphis::test::MetadataProps{},
           kataglyphis::test::MetadataProps{ { "kataglyphis.output", "rotated_boxes" } } }) {
        const TempFile model("kataglyphis-auto", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses, metadata));
        auto config = two_class_config(model);
        config.output_layout = detection::YoloOutputLayout::Auto;
        detection::YoloDetector detector;
        EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidOutputShape);
        EXPECT_FALSE(detector.is_initialized());
    }
}

TEST(YoloDetector, AModelThatNamesAnotherPreprocessingFailsInitialize)
{
    const TempFile model("kataglyphis-preprocess",
      ".onnx",
      kataglyphis::test::yolo_reshape_model(kTwoClasses, { { "kataglyphis.preprocess", "letterbox" } }));
    auto config = two_class_config(model);
    config.preprocess_mode = detection::FramePreprocessMode::Stretch;
    detection::YoloDetector detector;
    EXPECT_EQ(kataglyphis::test::error_of(detector.initialize(config)), detection::OnnxError::InvalidInputShape);
    EXPECT_FALSE(detector.is_initialized());
    // The fitting the model names passes, and so does a model that names none.
    config.preprocess_mode = detection::FramePreprocessMode::Letterbox;
    EXPECT_TRUE(detector.initialize(config).has_value());
    const TempFile silent("kataglyphis-preprocess", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    EXPECT_TRUE(detector.initialize(two_class_config(silent)).has_value());
}

TEST(YoloDetector, AnOutputOfTheWrongClassCountIsInvalidOutputShape)
{
    const TempFile model("kataglyphis-yolov8", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    auto config = two_class_config(model);
    config.output_layout = detection::YoloOutputLayout::CenterScoresByAnchor;
    config.num_classes = 3;
    detection::YoloDetector detector;
    ASSERT_TRUE(detector.initialize(config).has_value());
    const std::vector<float> columns(kTwoClasses.elements(), 0.0F);
    EXPECT_EQ(kataglyphis::test::error_of(detector.detect(columns, 7, 2)), detection::OnnxError::InvalidOutputShape);
}

TEST(YoloDetector, TheConfiguredThreadCountReachesTheOrtSession)
{
    const auto parsed = kataglyphis::config::parse_inference_config(
      "[model]\ninput_width = 7\ninput_height = 2\nintra_op_threads = 3\nlabels = [\"a\", \"b\"]\n");
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed->model.intra_op_threads, 3U);
    auto config = *detection::yolo_config_from(parsed->model);
    EXPECT_EQ(config.intra_op_num_threads, 3);
    EXPECT_EQ(config.num_classes, 2);
    const TempFile model("kataglyphis-threads", ".onnx", kataglyphis::test::yolo_reshape_model(kTwoClasses));
    config.model_path = model.path();
    detection::YoloDetector detector;
    EXPECT_EQ(detector.applied_intra_op_num_threads(), 0);
    ASSERT_TRUE(detector.initialize(config).has_value());
    EXPECT_EQ(detector.applied_intra_op_num_threads(), 3);

    const auto unset = kataglyphis::config::parse_inference_config("[model]\n");
    ASSERT_TRUE(unset.has_value());
    EXPECT_EQ(
      detection::yolo_config_from(unset->model)->intra_op_num_threads, detection::YoloConfig{}.intra_op_num_threads);
}
