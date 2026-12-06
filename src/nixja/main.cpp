#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <argparse/argparse.hpp>
#include <nix/store/globals.hh>
#include <nix/store/store-open.hh>
#include <nix/store/submit-store.hh>
#include <nix/util/logging.hh>

#include "build_context.hpp"
#include "logging.hpp"
#include "nixja.hpp"
#include "nixja_gen.hpp"

namespace fs = expected_fs;

static std::unique_ptr<argparse::ArgumentParser> make_parser() {
    // TODO: To replicate NINJA we should copy the cmd line format from libninja
    // Meson checks the Ninja version before accepting NINJA=nixja.
    auto program = std::make_unique<argparse::ArgumentParser>("nixja", "1.8.2");
    program->add_description("A Ninja compatible build system for Nix.");
    program->add_argument("target")
        .help("Build the specified target")
        .nargs(argparse::nargs_pattern::any)
        .metavar("TARGET");
    program->add_argument("-C")
        .help("Change to DIR before doing anything else")
        .default_value("./.")
        .metavar("DIR");
    program->add_argument("-f")
        .help("specify input build file [default=build.ninja]")
        .default_value("build.ninja")
        .metavar("FILE");
    program->add_argument("-t")
        .help("run a subtool (use '-t list' to list subtools)")
        .choices("restat", "clean", "cleandead", "compdb", "list", "drv", "submit")
        .metavar("TOOL");
    return program;
}

static Result<fs::path> resolve_build_dir(const fs::path& source_root, const fs::path& requested_dir) {
    const auto build_root = fs::canonical(source_root / requested_dir);
    if (!build_root)
        return Err("Invalid build directory specified with -C {}: {}", requested_dir.string(), build_root.error().message());

    const auto is_directory = fs::is_directory(*build_root);
    if (!is_directory)
        return Err("Cannot inspect build directory {}: {}", build_root->string(), is_directory.error().message());
    if (!*is_directory)
        return Err("Invalid build directory specified with -C {}: not a directory", requested_dir.string());

    const auto relative = build_root->lexically_relative(source_root);
    if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
        return Err("Build directory must be inside the source root");
    return *build_root;
}

static Result<BuildContext> make_build_context(const argparse::ArgumentParser& program) {
    /// The directory where nixja is called from, and the directory that we
    /// add to the store as `source`.
    const auto current = TRY_EC(fs::current_path());
    const auto source_root = TRY_EC(fs::canonical(current));
    /// The directory where Ninja commands run and build.ninja is located.
    const auto build_root = TRY(resolve_build_dir(source_root, program.get<std::string>("-C")));
    /// The build directory relative to the source_root.
    const auto build_relative = build_root.lexically_relative(source_root);
    const auto ninja_file = build_root / program.get<std::string>("-f");

    nix::logger->setPrintBuildLogs(true);
    nix::experimentalFeatureSettings.experimentalFeatures.set("ca-derivations dynamic-derivations");
    nix::initLibStore(true);
    return BuildContext {
        .store = nix::openStore(),
        .targets = program.get<std::vector<std::string>>("target"),
        .source_root = source_root,
        .build_root = build_root,
        .build_relative = build_relative,
        .ninja_file = ninja_file,
    };
}

static void print_subtools() {
    std::cout << R"(ninja subtools:
      clean  clean built files
     compdb  dump JSON compilation database to stdout
        drv  print the generated derivation path
     submit  submit the generated derivation as the current builder output
     restat  restats all outputs in the build log
  cleandead  clean built files that are no longer produced by the manifest
)";
}

static Result<void> dispatch(const argparse::ArgumentParser& program) {
    const auto tool = program.present<std::string>("-t");
    if (tool) {
        if (*tool == "list") {
            print_subtools();
            return { };
        }
        if (*tool == "restat" || *tool == "clean" || *tool == "cleandead" || *tool == "compdb")
            return { };
        if (*tool == "submit") {
            const auto ctx = TRY(make_build_context(program));
            const auto drv = TRY(nixja_gen(ctx));
            auto* submit = dynamic_cast<nix::SubmitStore*>(ctx.store.get());
            if (!submit)
                return Err("Store does not support submitting outputs");
            submit->submitOutput(nix::SingleDerivedPath::Opaque { ctx.store->parseStorePath(drv) }, "out");
            return { };
        }
        if (*tool == "drv") {
            const auto ctx = TRY(make_build_context(program));
            const auto drv = TRY(nixja_gen(ctx));
            std::cout << drv << '\n';
            return { };
        }
        return Err("Unknown subtool: {}", *tool);
    }
    return nixja(TRY(make_build_context(program)));
}

int main(int argc, char* argv[]) {
    init_logging("nixja", spdlog::level::debug);
    auto program = make_parser();
    try {
        program->parse_args(argc, argv);
    } catch (const std::exception& err) {
        std::cerr << err.what() << std::endl;
        std::cerr << *program;
        return 1;
    }
    try {
        const auto result = dispatch(*program);
        if (!result.has_value()) {
            spdlog::error(result.error());
            return 1;
        }
    } catch (const std::exception& err) {
        spdlog::error("{}", err.what());
        return 1;
    }
    return 0;
}
