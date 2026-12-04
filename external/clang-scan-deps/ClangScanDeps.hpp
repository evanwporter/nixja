#pragma once

#include <memory>
#include <string>
#include <vector>

#include "clang/DependencyScanning/DependencyScanningService.h"
#include "clang/Tooling/Tooling.h"

namespace clang::tooling {
    class CompilationDatabase;
}

struct ScanResult {
    std::string input;
    std::string output;
    std::vector<std::string> dependencies;
};

struct ScanOptions {
    clang::dependencies::ScanningMode mode = clang::dependencies::ScanningMode::DependencyDirectivesScan;

    clang::dependencies::ScanningOptimizations optimizations = clang::dependencies::ScanningOptimizations::Default;

    bool eager_load_modules = false;
    bool invoke_compiler_for_resource_dir = false;
    bool verbatim_args = false;
    bool verbose = false;
    bool print_timing = false;

    unsigned num_threads = 0;
};

std::vector<ScanResult> clang_scan_deps(
    std::unique_ptr<clang::tooling::CompilationDatabase>
        compilation_database,
    const ScanOptions& options = { });
