#pragma once

// Nix defines a `debug(...)` macro that conflicts with spdlog.
#ifdef debug
#undef debug
#endif

#include <memory>
#include <cstdlib>
#include <filesystem>
#include <string>

#include <spdlog/cfg/env.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

// Do not follow symlinks: the tree shows what is staged, not the entire store.
inline void log_build_tree(const std::filesystem::path& fallback_root) {
    namespace fs = std::filesystem;
    const char* build_top = std::getenv("NIX_BUILD_TOP");
    const fs::path root = build_top && *build_top ? fs::path(build_top) : fallback_root;
    spdlog::info("Build tree: {}", root.string());
    std::error_code error;
    fs::recursive_directory_iterator it(root, fs::directory_options::none, error), end;
    if (error) {
        spdlog::warn("Cannot list build tree {}: {}", root.string(), error.message());
        return;
    }
    while (it != end) {
        const auto path = it->path();
        const auto status = it->symlink_status(error);
        if (error) {
            spdlog::warn("Cannot inspect {}: {}", path.string(), error.message());
            error.clear();
        } else if (fs::is_symlink(status)) {
            const auto target = fs::read_symlink(path, error);
            if (error) {
                spdlog::warn("Cannot read symlink {}: {}", path.string(), error.message());
                error.clear();
            } else {
                spdlog::info("  {} -> {}", path.string(), target.string());
            }
        } else {
            spdlog::info("  {}{}", path.string(), fs::is_directory(status) ? "/" : "");
        }
        it.increment(error);
        if (error) {
            spdlog::warn("Cannot continue listing build tree: {}", error.message());
            break;
        }
    }
}

inline void init_logging(
    const std::string& prefix,
    spdlog::level::level_enum level = spdlog::level::info) {

    auto logger = spdlog::stderr_color_mt(prefix);

    logger->set_pattern("[%n] [%^%l%$] %v");
    logger->set_level(level);

    spdlog::set_default_logger(std::move(logger));
    spdlog::cfg::load_env_levels();
}
