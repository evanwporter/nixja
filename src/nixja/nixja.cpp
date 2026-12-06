#include <filesystem>
#include <string>
#include <vector>

#include <fmt/format.h>
#include <fmt/ranges.h>

#include <nix/store/build.hh>
#include <nix/store/globals.hh>
#include <nix/store/local-fs-store.hh>
#include <nix/store/store-api.hh>
#include <nix/store/submit-store.hh>

#include <nlohmann/json.hpp>

#include <expected_fs.hpp>

#include <sys/wait.h>
#include <unistd.h>

#include "common.hpp"
#include "nixja.hpp"
#include "nixja_gen.hpp"

using json = nlohmann::json;

// TODO: allow specifying a store that's not /nix/store
// TODO: Test if I can run this in a standard nix derivation as if it was ninja or something
// TODO: Add the -C arg like ninja -C build
Result<void> nixja(const BuildContext& ctx) {
    const auto drv_path = TRY(nixja_gen(ctx));
    try {
        if (std::getenv("NIX_BUILD_TOP")) {
            auto* submit = dynamic_cast<nix::SubmitStore*>(ctx.store.get());
            if (!submit)
                return Err("Store does not support submitting outputs; builder-rpc-v0 is required");

            // Equivalent to the install phase ($installPhase)
            submit->submitOutput(nix::SingleDerivedPath::Opaque { ctx.store->parseStorePath(drv_path) }, "out");
            return { };
        }
        // Building this one derivation causes Nix to resolve the generator's
        // dynamic output and build the derivation it emits.
        auto results = ctx.store->getBuilder()->buildPathsWithResults(
            { nix::DerivedPath::parse(*ctx.store, drv_path + "^out") });

        auto& result = results.at(0);
        result.tryThrowBuildError();

        const auto& output = result.tryGetSuccess()->builtOutputs.at("out").outPath;
        auto* local_store = dynamic_cast<nix::LocalFSStore*>(ctx.store.get());
        if (!local_store)
            return Err("Cannot create result link: store does not support local GC roots");
        local_store->addPermRoot(output, ctx.source_root / "result");
        const std::string output_path = ctx.store->printStorePath(output);

        fmt::println("{}", output_path);
    } catch (const nix::Error& error) {
        return Err("Build failed: {}", error.what());
    }
    return { };
}
