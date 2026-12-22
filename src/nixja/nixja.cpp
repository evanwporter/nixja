#include <nix/store/globals.hh>
#include <nix/store/store-api.hh>
#include <nix/store/submit-store.hh>

#include <expected_fs.hpp>

#include <sys/wait.h>
#include <unistd.h>

#include "common.hpp"
#include "nixja.hpp"
#include "nixja_gen.hpp"

using json = nlohmann::json;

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
