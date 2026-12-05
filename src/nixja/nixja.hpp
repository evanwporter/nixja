#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "common.hpp"

Result<void> nixja(const nix::ref<nix::Store> store, const std::string& drv_path, const std::filesystem::path& source_root);
