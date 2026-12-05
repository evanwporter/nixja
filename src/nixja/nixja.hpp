#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "common.hpp"

Result<void> nixja(const std::vector<std::string>& targets, const std::filesystem::path& requested_dir, const std::filesystem::path& ninja_file);
