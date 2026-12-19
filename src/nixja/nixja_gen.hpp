#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include <clang/Driver/Driver.h>
#include <llvm/ADT/SmallVector.h>
#include <tree_sitter/api.h>

#include <expected_fs.hpp>

#include "build_context.hpp"
#include "common.hpp"

struct CommandInvocation {
    std::string_view program;
    std::string_view command;

    // TODO: look into using std::size_t instead
    uint32_t program_offset;
};

bool is_compile_command(clang::driver::Driver& driver, llvm::ArrayRef<const char*> args);
std::unordered_set<std::string> parseCompileCommand(const std::string& command);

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
Result<std::string> nixja_gen(const BuildContext& ctx);

void collect_commands(const TSNode node, const std::string_view source, std::vector<CommandInvocation>& commands);
