#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "common.hpp"

Result<void> nixja(const nix::ref<nix::Store> store, const std::vector<std::string>& targets, const std::filesystem::path& source_root, const std::filesystem::path& build_dir, const std::filesystem::path& ninja_file);
