#include <filesystem>
#include <string>
#include <vector>

#include <fmt/format.h>
#include <fmt/ranges.h>

#include <nix/store/derived-path.hh>
#include <nix/store/downstream-placeholder.hh>
#include <nix/store/globals.hh>
#include <nix/store/local-fs-store.hh>
#include <nix/store/store-api.hh>
#include <nix/store/store-open.hh>
#include <nix/util/logging.hh>
#include <nix/util/serialise.hh>
#include <nix/util/source-accessor.hh>

#include <nlohmann/json.hpp>

#include <expected_fs.hpp>

#include <sys/wait.h>
#include <unistd.h>

#include "common.hpp"
#include "nixja.hpp"
#include "nixja_gen.hpp"

using json = nlohmann::json;
namespace fs = expected_fs;

// TODO: allow specifying a store that's not /nix/store
// TODO: Test if I can run this in a standard nix derivation as if it was ninja or something
// TODO: Add the -C arg like ninja -C build
Result<void> nixja(const std::vector<std::string>& targets, const fs::path& requested_dir, const fs::path& ninja_file) {
    /// The directory where nixja is called from, and the directory that we
    /// add to the store as `source`
    const fs::path source_root = TRY_EC(fs::current_path());

    /// The directory that becomes we run ninja commands from and is the absolute path of the build graph.
    /// Also the directory where the `build.ninja` file is located.
    const auto canonical_build_dir = fs::canonical(source_root / requested_dir);
    if (!canonical_build_dir)
        return Err(
            "Invalid build directory specified with -C {}: {}",
            requested_dir.string(),
            canonical_build_dir.error().message());
    const fs::path build_dir = *canonical_build_dir;

    /// The build directory relative to the source_root
    const fs::path build_relative = build_dir.lexically_relative(source_root);

    // Make sure that passed build_dir is inside the source_root
    if (build_relative.empty() || build_relative.is_absolute() || (*build_relative.begin() == ".."))
        return Err("Build directory must be inside the source root");

    nix::logger->setPrintBuildLogs(true);
    nix::experimentalFeatureSettings.experimentalFeatures.set(
        "ca-derivations dynamic-derivations");

    nix::initLibStore(true);
    auto store = nix::openStore();

    const auto drv_path = TRY(nixja_gen(
        store,
        targets,
        source_root,
        build_dir,
        build_dir / ninja_file));

    try {
        // Building this one derivation causes Nix to resolve the generator's
        // dynamic output and build the derivation it emits.
        auto results = store->buildPathsWithResults(
            { nix::DerivedPath::parse(*store, drv_path + "^out") });

        auto& result = results.at(0);
        result.tryThrowBuildError();

        const auto& output = result.tryGetSuccess()->builtOutputs.at("out").outPath;
        auto* local_store = dynamic_cast<nix::LocalFSStore*>(store.get());
        if (!local_store)
            return Err("Cannot create result link: store does not support local GC roots");
        local_store->addPermRoot(output, source_root / "result");
        const std::string output_path = store->printStorePath(output);

        fmt::println("{}", output_path);
    } catch (const nix::Error& error) {
        return Err("Build failed: {}", error.what());
    }
    return { };
}
