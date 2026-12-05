#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <argparse/argparse.hpp>
#include <nix/store/globals.hh>
#include <nix/store/store-open.hh>
#include <nix/util/logging.hh>

#include "logging.hpp"
#include "nixja.hpp"
#include "nixja_gen.hpp"

int main(int argc, char* argv[]) {
    init_logging("nixja", spdlog::level::debug);

    // TODO: To replicate NINJA we should copy the cmd line format from libninja
    // Meson checks the Ninja version before accepting NINJA=nixja.
    argparse::ArgumentParser program("nixja", "1.8.2");
    program.add_description("A Ninja compatible build system for Nix.");
    program.add_argument("target")
        .help("Build the specified target")
        .nargs(argparse::nargs_pattern::any)
        .metavar("TARGET");
    program.add_argument("-C")
        .help("Change to DIR before doing anything else")
        .default_value("./.")
        .metavar("DIR");
    program.add_argument("-f")
        .help("specify input build file [default=build.ninja]")
        .default_value("build.ninja")
        .metavar("FILE");
    program.add_argument("-t")
        .help("run a subtool (use '-t list' to list subtools)")
        .choices("restat", "clean", "cleandead", "compdb", "list", "drv")
        .metavar("TOOL");

    try {
        program.parse_args(argc, argv);
        if (const auto tool = program.present<std::string>("-t")) {
            if (*tool == "list") {
                std::cout << R"(ninja subtools:
      clean  clean built files
     compdb  dump JSON compilation database to stdout
        drv  print the generated derivation path
     restat  restats all outputs in the build log
  cleandead  clean built files that are no longer produced by the manifest
)";
                return 0;
            }

            if (*tool == "restat" || *tool == "clean" || *tool == "cleandead" || *tool == "compdb")
                return 0;
            if (*tool != "drv")
                return 1;
        }
    } catch (const std::exception& err) {
        std::cerr << err.what() << std::endl;
        std::cerr << program;
        return 1;
    }

    nix::logger->setPrintBuildLogs(true);
    nix::experimentalFeatureSettings.experimentalFeatures.set(
        "ca-derivations dynamic-derivations");
    nix::initLibStore(true);
    auto store = nix::openStore();

    const auto run = [&]() -> Result<void> {
        /// The directory where nixja is called from, and the directory that we
        /// add to the store as `source`
        const fs::path source_root = TRY_EC(fs::current_path());
        const fs::path requested_dir = program.get<std::string>("-C");
        /// The directory that becomes we run ninja commands from and is the absolute path of the build graph.
        /// Also the directory where the `build.ninja` file is located.
        const auto canonical_build_dir = fs::canonical(source_root / requested_dir);
        if (!canonical_build_dir)
            return Err("Invalid build directory specified with -C {}: {}",
                requested_dir.string(), canonical_build_dir.error().message());
        const fs::path build_dir = *canonical_build_dir;
        /// The build directory relative to the source_root
        const fs::path build_relative = build_dir.lexically_relative(source_root);
        // Make sure that passed build_dir is inside the source_root
        if (build_relative.empty() || build_relative.is_absolute() || *build_relative.begin() == "..")
            return Err("Build directory must be inside the source root");

        const auto& targets = program.get<std::vector<std::string>>("target");
        const auto ninja_file = build_dir / program.get<std::string>("-f");
        if (program.present<std::string>("-t") == "drv") {
            const auto drv_path = TRY(nixja_gen(store, targets, source_root, build_dir, ninja_file));
            std::cout << drv_path << '\n';
            return {};
        }
        return nixja(store, targets, source_root, build_dir, ninja_file);
    };
    const auto result = run();

    if (!result.has_value()) {
        spdlog::error(result.error());
        return 1;
    }

    return 0;
}
