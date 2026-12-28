module;

#include <expected>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

export module kataglyphis.oxidant_text_engine;

import kataglyphis.text_generation;

export namespace kataglyphis::text {

/// OxidANT's text generator with TextGenerator's contract; the differences: docs/source/text_generation.rst.
class OxidantTextEngine
{
  public:
    OxidantTextEngine();
    ~OxidantTextEngine();

    OxidantTextEngine(const OxidantTextEngine &) = delete;
    auto operator=(const OxidantTextEngine &) -> OxidantTextEngine & = delete;
    OxidantTextEngine(OxidantTextEngine &&) = delete;
    auto operator=(OxidantTextEngine &&) -> OxidantTextEngine & = delete;

    [[nodiscard]] auto initialize(const std::filesystem::path &model_dir, ExecutionProvider provider)
      -> std::expected<void, TextGenError>;
    [[nodiscard]] auto is_initialized() const -> bool;
    [[nodiscard]] auto generate(const std::vector<ChatMessage> &messages,
      const GenerationOptions &options,
      const TextCallback &on_text) -> std::expected<GenerationResult, TextGenError>;
    [[nodiscard]] auto last_error() const -> std::string;
    void request_cancel() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/// OxidANT's engine when KATAGLYPHIS_TEXT_ENGINE, read once per process, asks for it; otherwise null.
[[nodiscard]] auto make_oxidant_text_engine() -> std::unique_ptr<OxidantTextEngine>;

}// namespace kataglyphis::text
