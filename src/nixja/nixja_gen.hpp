#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include <clang/Driver/Driver.h>
#include <llvm/ADT/SmallVector.h>
#include <tree_sitter/api.h>

#include <expected_fs.hpp>

#include "common.hpp"

namespace fs = expected_fs;

struct Command {
    /// The command to run
    std::string command;

    /// A set of every input src (into the nix store) that this command requires
    std::unordered_set<std::string> inputSrcs;
};

struct CommandInvocation {
    std::string_view program;
    std::string_view command;

    // TODO: look into using std::size_t instead
    uint32_t program_offset;
};

bool is_compile_command(clang::driver::Driver& driver, llvm::ArrayRef<const char*> args);

/**
 * @brief Generates a Nix derivation for targets in a Ninja build graph.
 *
 * Create the buildable derivation for a Ninja target. Depfile-producing
 * targets are wrapped so Nix follows their dynamic output.
 *
 * @param targets Ninja targets to build, or an empty list for the defaults.
 * @param source_root The directory where `nixja` is called from.
 * @param build_dir The directory to run commands from.
 * @param ninja_file The build.ninja file relative to the build_dir.
 * @return The Nix store path of the generated derivation
 */
Result<std::string> nixja_gen(const nix::ref<nix::Store> store, const std::vector<std::string>& targets, const fs::path& source_root, const fs::path& build_root, const fs::path& ninja_file);

void collect_commands(const TSNode node, const std::string_view source, std::vector<CommandInvocation>& commands);

/// Given a generic NINJA command, we parse all the possible NIX STORE paths from it
/// We also rework the program (the first arg in the command), so that it complies.
///
/// For example if the program is an absolute path under source_root, then we add the path
/// to the store and replace the program with the path from the store.
/// TODO: Parse the complex shell syntax like program1 && program2
/// TODO: Rework to flow better & DRY
Result<Command> parseCommand(
    const std::string& command,
    const fs::path& source_root,
    const fs::path& build_root,
    const fs::path& build_relative,
    const std::string& source_store_path,
    const nix::ref<nix::Store> store,
    const std::unordered_set<std::string>& generated_inputs = {});
