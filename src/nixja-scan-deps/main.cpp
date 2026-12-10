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

        const fs::path configured_task_path = NIXJA_TASK_PATH;
        const fs::path task_path = configured_task_path.is_absolute()
            ? configured_task_path
            : source_root / configured_task_path;

        // TODO: not technically necessary since this is set in nixja gen
        for (auto& entry : database)
            entry["directory"] = build_root.string();

        json scan_database = database;

        // HACK: This entire block is unnecessary if we use the nix build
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

                // Replace $NIX_BUILD_TOP in each command with the source_root
                for (auto& arg : args) {
                    std::string expanded(arg);
                    for (const std::string variable : { "${NIX_BUILD_TOP}", "$NIX_BUILD_TOP/" }) {
                        size_t pos = 0;
                        while ((pos = expanded.find(variable, pos)) != std::string::npos) {
                            const auto replacement = source_root.string() + (variable.back() == '/' ? "/" : "");
                            expanded.replace(pos, variable.size(), replacement);
                            pos += replacement.size();
                        }
                    }
                    arg = saver.save(expanded).data();
                }

                // HACK: This is super hacky
                // Ideally we set C_INCLUDE_PATH & CXX_INCLUDE_PATH in a wrapper script
                // Clang's in-process driver does not run Nix compiler wrappers.
                // Supply the wrapper's implicit headers and resource directory.
                const fs::path compiler_name = fs::path(args.front()).filename();
                for (const auto& item : entry.value("nixja_inputs", json::array())) {
                    const fs::path wrapper = item.get<std::string>();
                    if (!fs::exists(wrapper / "bin" / compiler_name))
                        continue;
                    // Clang's in-process driver otherwise searches host system
                    // directories, even when the wrapped compiler is GCC.
                    // Nix wrapper flags and the scanner wrapper provide the
                    // intended system include paths explicitly.
                    if (fs::exists(wrapper / "nix-support" / "cc-cflags"))
                        args.push_back("-nostdlibinc");
                    for (const auto* name : { "cc-cflags", "libc-cflags", "libcxx-cxxflags" }) {
                        std::ifstream flags_file(wrapper / "nix-support" / name);
                        if (!flags_file)
                            continue;
                        const std::string flags((std::istreambuf_iterator<char>(flags_file)), { });
                        llvm::SmallVector<const char*> wrapper_args;
                        llvm::cl::TokenizeGNUCommandLine(flags, saver, wrapper_args);
                        for (const char* arg : wrapper_args)
                            args.push_back(arg);
                    }
                    break;
                }

                entry.erase("command");
                entry["arguments"] = std::move(args);
            }
        }
        const auto scan_results = clang_scan_deps(
            std::make_unique<NixjaCompilationDatabase>(scan_database));

        if (scan_results.size() != database.size())
            return Err("Unexpected number of dependency scan results");

        spdlog::debug(
            "Scanned dependencies for {} compilation commands",
            scan_results.size());

        nix::experimentalFeatureSettings.experimentalFeatures.set(
            "ca-derivations dynamic-derivations");
        nix::initLibStore(true);
        const nix::ref<nix::Store> store = nix::openStore();

        // Add `nixja-scan-deps` to the store and gets it path.
        // HACK: This is unnecessary if we use the nix build
        // TODO: We need put all of these hacks into their own function that
        // returns a vector of input srcs
        const fs::path canonical_task = fs::canonical(task_path);
        const fs::path task_command = store->isInStore(canonical_task.string())
            ? canonical_task
            : fs::path(store->printStorePath(store->addToStore(
                  nixja_store_name("nixja-task", "nixja-scan-deps"),
                  nix::makeFSSourceAccessor(canonical_task),
                  nix::ContentAddressMethod::Raw::NixArchive)));
        const auto [task_store_path, _] = store->toStorePath(task_command.string());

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

            const auto deps = TRY(classify_dependencies(
                dependencies, store, source_root, build_root));

            spdlog::debug(
                "Target {}: {} local dependencies, {} store dependencies",
                target,
                deps.local.size(),
                deps.store.size());

            std::vector<StoreFile> input_files;
            input_files.reserve(deps.local.size());
            for (const auto& path : deps.local)
                input_files.push_back(TRY(add_input_to_store(path, store, source_root, build_root)));

            TaskSpec task {
                // input_files are passed to nixja-task because its needs to link these files to places
                // under $NIX_BUILD_TOP
                .inputs = input_files,
                .build_relative = build_relative,
                .command = entry.at("command").get<std::string>(),
                .description = entry.at("description").get<std::string>(),
            };

            for (const auto& item : entry.at("nixja_outputs"))
                task.outputs.emplace_back(item.get<std::string>());

            std::vector<std::string> inputSrcs;

            // input files are also added to the input.src so they are available to the derivation
            for (const auto& file : input_files)
                inputSrcs.push_back(file.source_store_path.filename().string());

            // HACK: add calculated path to nixja-task to input srcs
            inputSrcs.push_back(fs::path(store->printStorePath(task_store_path)).filename().string());

            /// HACK: We add each library `nixja-task` needs to the derivations input srcs
            /// This is unnecessary when we build through nix
            for (const auto& path : {
                     NIX_STORE_PACKAGE_PATH,
                     NIX_UTIL_PACKAGE_PATH,
                     FMT_PACKAGE_PATH,
                     SPDLOG_PACKAGE_PATH,
                     CC_PACKAGE_PATH })
                inputSrcs.push_back(fs::path(path).filename().string());

            // Add each system dependency to the derivations input.srcs. These are files located
            // in the nix store
            for (const auto& path : deps.store)
                inputSrcs.push_back(fs::path(path).filename().string());

            for (const auto& item :
                 entry.value("nixja_inputs", json::array())) {

                const std::string path = item.get<std::string>();
                if (store->isInStore(path)) {
                    const auto [root, ignored_subpath] = store->toStorePath(path);
                    inputSrcs.push_back(fs::path(store->printStorePath(root)).filename().string());
                }
            }

            // Get rid of duped entries in inputSrcs
            std::sort(inputSrcs.begin(), inputSrcs.end());
            inputSrcs.erase(std::unique(inputSrcs.begin(), inputSrcs.end()), inputSrcs.end());

            /// The name of the nix derivation output. Like `$out`. Since the derivation has multiple outputs,
            /// each one needs its own name.
            const std::string name = entry.at("nixja_output").get<std::string>();

            /// The path to our generated derivation. The generated derivation describes how to build the relevant
            /// Ninja edge.
            const auto drv = TRY(writeDerivation(store, {
                                                            .name = "compile-scan-batch-" + name.substr(0, name.size() - 4),
                                                            .storeNamePrefix = "nixja-gen",
                                                            .buildPhase = make_task_command(task, task_command),
                                                            .outputMethod = "nar",
                                                            .inputSrcs = inputSrcs,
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
