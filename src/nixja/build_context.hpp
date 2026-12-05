#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <nix/store/store-api.hh>

// Paths and inputs shared by build generation and execution.
struct BuildContext {
    nix::ref<nix::Store> store;
    std::vector<std::string> targets;
    std::filesystem::path source_root;
    std::filesystem::path build_root;
    std::filesystem::path build_relative;
    std::filesystem::path ninja_file;
};
