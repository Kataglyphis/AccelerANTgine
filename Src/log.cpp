module;

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "environment.hpp"
#include "log_level.hpp"
#include "oxidant_bridge/diagnostics.h"
#include "spdlog/logger.h"
#include "spdlog/sinks/base_sink.h"
#include "spdlog/sinks/callback_sink.h"
#include "utf8_path.hpp"

module kataglyphis.log;

namespace kataglyphis::log {

namespace {
    constexpr const char *kEnvironmentVariable = "ACCELERANTGINE_LOG_LEVEL";
    constexpr const char *kLinePattern = "[accelerantgine:%l] %v";
    constexpr int kUnresolved = -1;

    std::atomic<int> g_level{ kUnresolved };
    std::mutex g_sink_mutex;
    Sink g_sink;

    auto from_spdlog(spdlog::level::level_enum message_level) -> Level
    {
        switch (message_level) {
        case spdlog::level::trace:
            return Level::Trace;
        case spdlog::level::debug:
            return Level::Debug;
        case spdlog::level::info:
            return Level::Info;
        case spdlog::level::warn:
            return Level::Warning;
        case spdlog::level::err:
        case spdlog::level::critical:
            return Level::Error;
        case spdlog::level::off:
        case spdlog::level::n_levels:
            break;
        }
        return Level::Off;
    }

    // The C runtime's stderr, which the test harness redirects; spdlog's Windows sink writes the Win32 handle.
    class CRuntimeStderrSink final : public spdlog::sinks::base_sink<std::mutex>
    {
      protected:
        void sink_it_(const spdlog::details::log_msg &message) override
        {
            spdlog::memory_buf_t formatted;
            formatter_->format(message, formatted);
            std::fwrite(formatted.data(), 1, formatted.size(), stderr);
        }
        void flush_() override { std::fflush(stderr); }
    };

    // The threshold lives in enabled(), so the logger passes on everything it is given.
    auto backend() -> std::shared_ptr<spdlog::logger> &
    {
        static std::shared_ptr<spdlog::logger> logger = [] {
            auto created = std::make_shared<spdlog::logger>("accelerantgine", std::make_shared<CRuntimeStderrSink>());
            created->set_pattern(kLinePattern);
            created->set_level(spdlog::level::trace);
            return created;
        }();
        return logger;
    }
}// namespace

auto release_build() noexcept -> bool
{
#if defined(NDEBUG)
    return true;
#else
    return false;
#endif
}

auto build_default_level() noexcept -> Level { return antfrastructure::log_level::build_default(release_build()); }

auto parse_level(std::string_view text) noexcept -> std::optional<Level>
{ return antfrastructure::log_level::parse(text); }

auto level_from_environment(std::optional<std::string_view> value) noexcept -> Level
{ return antfrastructure::log_level::from_environment(value, release_build()); }

auto level() noexcept -> Level
{
    int current = g_level.load(std::memory_order_acquire);
    if (current == kUnresolved) {
        const std::optional<std::string> value = antfrastructure::environment::variable(kEnvironmentVariable);
        const int resolved = static_cast<int>(level_from_environment(value));
        // A concurrent set_level wins over the environment default.
        if (g_level.compare_exchange_strong(current, resolved, std::memory_order_acq_rel)) { current = resolved; }
    }
    return static_cast<Level>(current);
}

void set_level(Level threshold) noexcept { g_level.store(static_cast<int>(threshold), std::memory_order_release); }

auto enabled(Level message_level) noexcept -> bool
{ return message_level != Level::Off && static_cast<int>(message_level) >= static_cast<int>(level()); }

void set_sink(Sink sink)
{
    const std::scoped_lock lock(g_sink_mutex);
    g_sink = std::move(sink);
    auto &logger = backend();
    logger->sinks().clear();
    if (g_sink) {
        logger->sinks().push_back(
          std::make_shared<spdlog::sinks::callback_sink_mt>([](const spdlog::details::log_msg &msg) {
              if (g_sink) { g_sink(from_spdlog(msg.level), std::string_view(msg.payload.data(), msg.payload.size())); }
          }));
    } else {
        logger->sinks().push_back(std::make_shared<CRuntimeStderrSink>());
    }
    // A sink added after set_pattern has no formatter of its own, so the pattern is set again.
    logger->set_pattern(kLinePattern);
}

void write(Level message_level, std::string_view message)
{
    if (!enabled(message_level)) { return; }
    // Held across the log call: the callback sink reads g_sink on this thread, and set_sink swaps both.
    const std::scoped_lock lock(g_sink_mutex);
    backend()->log(antfrastructure::log_level::to_spdlog<spdlog::level::level_enum>(message_level),
      spdlog::string_view_t(message.data(), message.size()));
}

void drain_oxidant()
{
    namespace diagnostics = kataglyphis::oxidant::accel::diagnostics;
    const auto level_of = [](diagnostics::LogLevel logged) -> Level {
        switch (logged) {
        case diagnostics::LogLevel::Error:
            return Level::Error;
        case diagnostics::LogLevel::Warn:
            return Level::Warning;
        case diagnostics::LogLevel::Info:
            return Level::Info;
        case diagnostics::LogLevel::Debug:
        case diagnostics::LogLevel::Trace:
            break;
        }
        return Level::Debug;
    };
    for (const auto &record : diagnostics::take_log_records()) {
        write(level_of(record.level), { record.message.data(), record.message.size() });
    }
}

auto path_text(const std::filesystem::path &path) -> std::string
{ return antfrastructure::utf8_paths::utf8_text(path); }

}// namespace kataglyphis::log
