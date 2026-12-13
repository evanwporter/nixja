#include <filesystem>
#include <string>
#include <vector>

#include <fmt/format.h>
#include <fmt/ranges.h>

#include <nix/store/globals.hh>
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
        auto* submit = dynamic_cast<nix::SubmitStore*>(ctx.store.get());
        if (!submit)
            return Err("Store does not support submitting outputs; builder-rpc-v0 is required");
        submit->submitOutput(nix::SingleDerivedPath::Opaque { ctx.store->parseStorePath(drv_path) }, "out");
        return { };
    } catch (const nix::Error& error) {
        return Err("Build failed: {}", error.what());
    }
    return { };
}
