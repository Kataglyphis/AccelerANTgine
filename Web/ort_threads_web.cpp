// The browser's answer to the engine's thread default, which YoloConfig asks for; ONNX Runtime Web counts its own threads.
module kataglyphis.onnx_inference;

namespace kataglyphis::inference {

auto shipped_ort_threads() -> int { return 1; }

}// namespace kataglyphis::inference
