#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <argparse/argparse.hpp>

#include "logging.hpp"
#include "nixja.hpp"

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
        .choices("restat", "clean", "cleandead", "compdb", "list")
        .metavar("TOOL");

    try {
        program.parse_args(argc, argv);
        if (const auto tool = program.present<std::string>("-t")) {
            if (*tool == "list") {
                std::cout << R"(ninja subtools:
      clean  clean built files
     compdb  dump JSON compilation database to stdout
     restat  restats all outputs in the build log
  cleandead  clean built files that are no longer produced by the manifest
)";
                return 0;
            }

            if (*tool == "restat" || *tool == "clean" || *tool == "cleandead" || *tool == "compdb")
                return 0;
            return 1;
        }
    } catch (const std::exception& err) {
        std::cerr << err.what() << std::endl;
        std::cerr << program;
        return 1;
    }

    // TODO: Support more targets
    const auto& targets = program.get<std::vector<std::string>>("target");
    const auto result = nixja(targets, program.get<std::string>("-C"), program.get<std::string>("-f"));

    if (!result.has_value()) {
        spdlog::error(result.error());
        return 1;
    }

    return 0;
}
