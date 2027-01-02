#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_set>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include <nix/store/content-address.hh>
#include <nix/store/globals.hh>
#include <nix/store/store-api.hh>
#include <nix/store/store-open.hh>
#include <nix/store/submit-store.hh>
#include <nix/util/source-accessor.hh>

#include <fmt/format.h>
#include <llvm/Support/Allocator.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/StringSaver.h>
#include <nlohmann/json.hpp>

#include "ClangScanDeps.hpp"

#include "common.hpp"
#include "compilation_database.hpp"
#include "logging.hpp"

namespace fs = std::filesystem;

using json = nlohmann::json;

struct Dependencies {
    /// A list of source and header files located under the `project_root`
    /// These paths need to be added to the store
    std::unordered_set<std::string> local;

    /// A list of paths inside the nix store. These paths are already in
    /// in the store
    std::unordered_set<std::string> store;
};

// Preserve existing local include directories even when no scanned file is
// inside them. Some compilers (gcc) reject missing -I directories with -Werror.
// TODO: Perhaps move into nixja-task?
std::string create_include_directories(const std::string& command, const fs::path& source_root, const fs::path& build_root) {
    llvm::BumpPtrAllocator allocator;
    llvm::StringSaver saver(allocator);
    llvm::SmallVector<const char*> args;
    llvm::cl::TokenizeGNUCommandLine(command, saver, args);
    std::string prefix;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg(args[i]);
        for (const std::string_view option : { "-isystem", "-iquote", "-idirafter", "-I" }) {
            std::string path;
            if (arg == option && i + 1 < args.size())
                path = args[++i];
            else if (arg.starts_with(option) && arg.size() > option.size())
                path = arg.substr(option.size());
            else
                continue;
            const fs::path directory = build_root / path;
            if (is_within(directory.lexically_normal(), source_root) && fs::is_directory(directory)) {
                std::string quoted = "'";
                for (char c : directory.string())
                    quoted += c == '\'' ? "'\\''" : std::string(1, c);
                prefix += "mkdir -p -- " + quoted + "' && ";
            }
            break;
        }
    }
    return prefix;
}

/// Split the list of dependencies (provided by `clang-scan-deps`) into local
/// and store.
Result<Dependencies> classify_dependencies(
    const std::vector<std::string>& dependencies,
    const nix::ref<nix::Store>& store,
    const fs::path& source_root,
    const fs::path& build_root) {

    Dependencies result;

    for (const auto& dependency : dependencies) {
        const auto path = TRY(normalize_path(
            dependency, source_root, build_root, store));

        TRY(validate_input_path(
            path, source_root, build_root, store));

        // Absolute means its a nix store path
        if (path.is_absolute()) {
            const auto [root, subpath] = store->toStorePath(path.string());

            result.store.insert(
                store->printStorePath(root));
        } else {
            result.local.insert(path.generic_string());
        }
    }

    return result;
}

// clang-scan-deps needs absolute working directories, which are only known
// after the source tree has been reconstructed in the builder.
Result<void> nixja_scan_deps(const fs::path& compilation_database, const fs::path& build_root) {
    try {
        const fs::path source_root = fs::current_path();

        if (!is_within(build_root, source_root))
            return Err(
                "Build directory ({}) is outside source root ({})",
                build_root.string(),
                source_root.string());

        if (!fs::is_directory(build_root))
            return Err(
                "Invalid build directory: {}",
                build_root.string());

        const fs::path build_relative = build_root.lexically_relative(source_root);

        std::ifstream input(compilation_database);
        if (!input)
            return Err("Cannot open compilation database");
        json database = json::parse(input);
        if (!database.is_array() || database.empty())
            return Err("Compilation database must be a non-empty array");
        spdlog::debug("Scanning dependencies for {} compilation commands", database.size());
        spdlog::debug("Compilation database: {}; source root: {}", compilation_database.string(), source_root.string());

        const fs::path task_command = NIXJA_TASK_PATH;

        // TODO: not technically necessary since this is set in nixja gen
        for (auto& entry : database)
            entry["directory"] = build_root.string();

        json scan_database = database;

        {
            // Add some stuff to each entry of the database
            for (auto& entry : scan_database) {
                // Force a unique dependency target for each entry, even if
                // the original command specifies its own -MT or -MQ.
                llvm::BumpPtrAllocator allocator;
                llvm::StringSaver saver(allocator);
                llvm::SmallVector<const char*> args;
                llvm::cl::TokenizeGNUCommandLine(entry.at("command").get<std::string>(), saver, args);
                if (args.empty())
                    return Err("Compilation command is empty");

                // Clang's in-process driver does not execute the Nix compiler wrapper (ie: `gcc-wrapper`),
                // so explicitly forward its compilation flags.
                if (const auto* flags = std::getenv("NIX_CFLAGS_COMPILE")) {
                    llvm::SmallVector<const char*> nix_args;
                    llvm::cl::TokenizeGNUCommandLine(flags, saver, nix_args);
                    args.insert(args.end(), nix_args.begin(), nix_args.end());
                }

                entry.erase("command");
                entry["arguments"] = std::move(args);
            }
        }

        ScanOptions scan_options;

        // Dependency-directives scanning omits files referenced by #embed.
        scan_options.mode = clang::dependencies::ScanningMode::CanonicalPreprocessing;
        const auto scan_results = clang_scan_deps(
            std::make_unique<NixjaCompilationDatabase>(scan_database), scan_options);

        if (scan_results.size() != database.size())
            return Err("Unexpected number of dependency scan results");

        spdlog::debug(
            "Scanned dependencies for {} compilation commands",
            scan_results.size());

        nix::experimentalFeatureSettings.experimentalFeatures.set(
            "ca-derivations dynamic-derivations");
        nix::initLibStore(true);
        const nix::ref<nix::Store> store = nix::openStore();

        const auto [task_store_path, _] = store->toStorePath(task_command.string());

        StoreFileCache store_file_cache;
        for (const auto& [entry, scan_result] :
             std::views::zip(database, scan_results)) {

            const std::string target = entry.at("output").get<std::string>();

            if (scan_result.output != target)
                return Err("Dependency result mismatch for " + target);

            /// The list of dependencies as provided by clang-scan-deps + additional
            /// input files from ninja
            auto dependencies = scan_result.dependencies;

            // Merge the list of ninja provided inputs into the total list of scanned dependencies
            for (const auto& input : entry.value("nixja_ninja_inputs", json::array()))
                dependencies.push_back(input.get<std::string>());

            auto deps = TRY(classify_dependencies(
                dependencies, store, source_root, build_root));

            spdlog::debug(
                "Target {}: {} local dependencies, {} store dependencies",
                target,
                deps.local.size(),
                deps.store.size());

            TaskSpec task {
                .source_root = source_root,
                .build_relative = build_relative,
                .command = entry.at("command").get<std::string>(),
                .description = entry.at("description").get<std::string>(),
            };
            task.command = create_include_directories(task.command, source_root, build_root) + task.command;

            {
                // TODO: We can flatten task_inputs
                // TODO: Reserve the vectors in task_inputs first with deps.local
                TaskInputs task_inputs;

                for (const auto& path : deps.local)
                    TRY(add_input_to_store(path, store, source_root, build_root, task_inputs, store_file_cache));

                // input_files are passed to nixja-task because its needs to link these files to places
                // under source_root
                task.inputs = task_inputs.files;

                for (const auto& path : task_inputs.store_paths)
                    deps.store.insert(path);
            }

            for (const auto& item : entry.at("nixja_outputs"))
                task.outputs.emplace_back(item.get<std::string>());

            std::vector<std::string> inputSrcs;

            // input files are also added to the input.src so they are available to the derivation
            for (const auto& file : task.inputs) {
                const auto [root, subpath] = store->toStorePath(file.source_store_path.string());
                inputSrcs.push_back(fs::path(store->printStorePath(root)).filename().string());
            }

            // HACK: add calculated path to nixja-task to input srcs
            inputSrcs.push_back(fs::path(store->printStorePath(task_store_path)).filename().string());

            // Add each system dependency to the derivations input.srcs. These are files located
            // in the nix store
            for (const auto& path : deps.store)
                inputSrcs.push_back(fs::path(path).filename().string());

            // Get rid of duped entries in inputSrcs
            std::sort(inputSrcs.begin(), inputSrcs.end());
            inputSrcs.erase(std::unique(inputSrcs.begin(), inputSrcs.end()), inputSrcs.end());

            /// The name of the nix derivation output. Like `$out`. Since the derivation has multiple outputs,
            /// each one needs its own name.
            const std::string name = entry.at("nixja_output").get<std::string>();

            const auto build_phase = make_task_command(task, task_command);

            /// The path to our generated derivation. The generated derivation describes how to build the relevant
            /// Ninja edge.
            const auto drv = TRY(writeDerivation(store, {
                                                            .name = "compile-scan-batch-" + name.substr(0, name.size() - 4),
                                                            .storeNamePrefix = "nixja-gen",
                                                            .buildPhase = build_phase,
                                                            .outputMethod = "nar",
                                                            .inputSrcs = inputSrcs,
                                                            .unsetEnv = { "src" },
                                                            .extraEnv = { { "nixjaTaskArgs", make_task_arguments(task) }, { "passAsFile", "nixjaTaskArgs" } },
                                                        }));

            auto* submit = dynamic_cast<nix::SubmitStore*>(store.get());
            if (!submit)
                return Err("Store does not support submitting outputs");

            // Equivalent to the install phase ($installPhase)
            submit->submitOutput(nix::SingleDerivedPath::Opaque { drv }, name);
            spdlog::debug("Submitted derivation for {} as {}", target, name);
        }
        spdlog::debug("Generated {} compilation derivations", database.size());
        return { };

    } catch (const std::exception& error) {
        return Err(error.what());
    }
}

int main(int argc, char* argv[]) {
    init_logging("nixja-scan-deps", spdlog::level::debug);

    fs::path build_root = ".";

    int opt;
    while ((opt = getopt(argc, argv, "C:")) != -1) {
        switch (opt) {
        case 'C':
            build_root = optarg;
            break;

        default:
            std::cerr << "Usage: nixja-scan-deps [-C DIR] COMPILATION_DATABASE\n";
            return 1;
        }
    }

    if (argc - optind != 1) {
        std::cerr << "Usage: nixja-scan-deps [-C DIR] COMPILATION_DATABASE\n";
        return 1;
    }

    // TODO: I use the following pattern a lot. I could replace it with a macro
    const auto result = nixja_scan_deps(
        argv[optind],
        fs::absolute(build_root).lexically_normal());

    if (!result.has_value()) {
        spdlog::error(result.error());
        return 1;
    }
}
