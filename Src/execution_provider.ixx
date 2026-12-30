export module kataglyphis.execution_provider;

export namespace kataglyphis::inference {

// The one provider list; the text generator answers ProviderUnavailable for the ones GenAI has no route to.
// OxidANT's bridge numbers them the same way. Qnn is a Snapdragon's NPU, SpacemiT the AI cores of a K3.
enum class ExecutionProvider { Cpu, Cuda, MigraphX, DirectML, Xnnpack, Dnnl, Qnn, SpacemiT };

}// namespace kataglyphis::inference
