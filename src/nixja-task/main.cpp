#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include <expected_fs.hpp>
#include <spdlog/spdlog.h>

#include "common.hpp"
#include "elf.hpp"
#include "libpatchelf.h"
#include "logging.hpp"

namespace fs = expected_fs;

Result<StoreFile> parseInput(const std::string& input) {
    const auto pos = input.find(':');

    if (pos == std::string::npos)
        return Err("Invalid input format: {}", input);

    const fs::path source = input.substr(0, pos);
    const fs::path destination = input.substr(pos + 1);

    if (source.empty()
        || destination.empty()
        || destination.is_absolute()
        || !is_within(destination, ".")) {
        return Err("Invalid input: {}", input);
    }

    return StoreFile { source, destination };
}

// Directory inputs must remain writable containers: another input may be
// staged below them, including a generated file that replaces a source file.
Result<void> stageDirectory(
    const fs::path& source,
    const fs::path& destination,
    const std::unordered_set<fs::path>& overlay_directories) {

    std::error_code ec;
    const auto status = std::filesystem::symlink_status(destination, ec);

    if (ec && ec != std::errc::no_such_file_or_directory)
        return Err("Cannot inspect staging directory '{}': {}", destination.string(), ec.message());

    if (std::filesystem::is_symlink(status)) {
        /// Absolute, resolved path to the symlinks target
        const auto previous = std::filesystem::canonical(destination, ec);

        if (ec)
            return Err("Cannot resolve staging directory '{}': {}", destination.string(), ec.message());

        TRY_EC(fs::remove(destination));
        TRY(stageDirectory(previous, destination, overlay_directories));
    }

    TRY_EC(fs::create_directories(destination));
    std::filesystem::directory_iterator entries(source, ec);
    if (ec)
        return Err("Cannot read input directory '{}': {}", source.string(), ec.message());

    // Iterates through every file and folder under `source` and symlinks the files to a
    // location under destination, and creates folders where needed.
    // For example:
    //   src -> /nix/store/.../src/
    //   src/main.cpp -> /nix/store/...-src_main.cpp
    for (const auto& entry : entries) {
        const auto target = destination / entry.path().filename();
        const auto status = entry.symlink_status(ec);

        if (ec)
            return Err("Cannot inspect input '{}': {}", entry.path().string(), ec.message());

        const bool overlay_link = std::filesystem::is_symlink(status)
            && overlay_directories.contains(target)
            && entry.is_directory(ec);

        if (ec && ec != std::errc::no_such_file_or_directory)
            return Err("Cannot inspect input '{}': {}", entry.path().string(), ec.message());

        ec.clear();
        if (std::filesystem::is_directory(status) || overlay_link) {
            TRY(stageDirectory(entry.path(), target, overlay_directories));
        } else {
            TRY_EC(fs::remove(target));
            TRY_EC(fs::create_symlink(entry.path(), target));
        }
    }
    return { };
}

/**
 * @brief Links all the necessary files from the nix store to the path under source_root.
 *
 * @param inputs List of inputs parsed from the command line args.
 * @param source_root Absolute source root; identical at every derivation layer
 * @return Success or an error if derivation creation fails.
 */
Result<void> linkPhase(
    const std::vector<StoreFile>& inputs,
    const fs::path& source_root,
    const fs::path& build_relative) {

    TRY_EC(fs::create_directories(source_root));
    std::unordered_set<fs::path> overlay_directories;
    for (const auto& input : inputs) {
        auto path = (source_root / input.file_relative).lexically_normal();
        while (path != source_root && overlay_directories.insert(path).second)
            path = path.parent_path();
    }
    for (const auto& store_file : inputs) {

        // Stage inputs from the Nix store.
        const auto destination = source_root / store_file.file_relative;

        TRY_EC(fs::create_directories(destination.parent_path()));

        if (TRY_EC(fs::is_directory(store_file.source_store_path))) {
            TRY(stageDirectory(store_file.source_store_path, destination.lexically_normal(), overlay_directories));
        } else {
            std::error_code error;
            std::filesystem::remove(destination, error);
            if (error)
                return Err(
                    "Cannot replace staged input '{}' from '{}': {}",
                    destination.string(),
                    store_file.source_store_path.string(),
                    error.message());
            // Some compilers (gcc) follow the symlink to its path in the nix store. This is bad
            // because the compiler will search for relative includes relative to the path in the
            // store. Copying ensures that it searches for said path in the build_dir
            // TODO: Brainstorm better ways than copying or add a config option to allow symlinking instead
            TRY_EC(fs::copy_file(store_file.source_store_path, destination));
        }
    }

    TRY_EC(fs::create_directories(source_root / build_relative));

    return { };
}

/// Return the directory of a leading `cd <dir> &&` in a shell command, if any.
/// Handles bare, single-quoted and double-quoted (without escapes) paths.
std::optional<std::filesystem::path> leadingCdDirectory(std::string_view command) {
    const auto skip_space = [&] {
        while (!command.empty() && (command.front() == ' ' || command.front() == '\t'))
            command.remove_prefix(1);
    };
    skip_space();
    if (!command.starts_with("cd ") && !command.starts_with("cd\t"))
        return std::nullopt;
    command.remove_prefix(3);
    skip_space();
    if (command.empty())
        return std::nullopt;

    std::string directory;
    if (command.front() == '\'' || command.front() == '"') {
        const char quote = command.front();
        const auto end = command.find(quote, 1);
        if (end == std::string_view::npos)
            return std::nullopt;
        directory = command.substr(1, end - 1);
        if (quote == '"' && directory.find_first_of("\\$`") != std::string::npos)
            return std::nullopt;
        command.remove_prefix(end + 1);
    } else {
        const auto end = command.find_first_of(" \t;&|");
        directory = command.substr(0, end);
        if (directory.find_first_of("\\$`'\"*?~") != std::string::npos)
            return std::nullopt;
        command.remove_prefix(end == std::string_view::npos ? command.size() : end);
    }
    skip_space();
    if (directory.empty() || !command.starts_with("&&"))
        return std::nullopt;
    return std::filesystem::path(directory);
}

// NOTE: inputs is currently unused
Result<void> buildPhase(
    const std::vector<StoreFile>& inputs,
    const std::vector<fs::path> outputs,
    const fs::path& source_root,
    const fs::path& build_relative,
    const std::string& description,
    const std::string& command,
    const std::string& rspfile,
    const std::string& rspfile_content) {
    // cd into the build directory
    TRY_EC(fs::current_path(source_root / build_relative));

    // Create the output directories
    for (const auto& output : outputs) {
        // A previous build's output may be present in the source snapshot.
        // Remove its symlink so the command can create a fresh file.
        std::error_code status_error;
        const auto status = std::filesystem::symlink_status(output, status_error);
        if (status_error && status_error != std::errc::no_such_file_or_directory)
            return Err("Cannot inspect output '{}': {}", output.string(), status_error.message());
        if (std::filesystem::is_symlink(status))
            TRY_EC(fs::remove(output));
        const fs::path parent = fs::path(output).parent_path();
        if (!parent.empty())
            TRY_EC(fs::create_directories(parent));
    }

    if (!rspfile.empty()) {
        const fs::path path(rspfile);
        if (path.is_absolute() || !is_within((build_relative / path).lexically_normal(), "."))
            return Err("Invalid response file path: {}", rspfile);
        if (!path.parent_path().empty())
            TRY_EC(fs::create_directories(path.parent_path()));
        std::error_code ec;
        std::filesystem::remove(path, ec);
        if (ec)
            return Err("Cannot replace response file '{}': {}", rspfile, ec.message());
        std::ofstream file(path, std::ios::binary);
        file << rspfile_content;
        file.close();
        if (!file)
            return Err("Cannot write response file: {}", rspfile);
    }

    // CMake creates every binary subdirectory at configure time and emits
    // commands like `cd <binary-subdir> && ...`. Only directories holding
    // inputs or outputs are staged here, so recreate the leading cd target.
    if (const auto directory = leadingCdDirectory(command)) {
        const auto absolute = (source_root / build_relative / *directory).lexically_normal();
        if (is_within(absolute, source_root))
            TRY_EC(fs::create_directories(absolute));
    }

    // Print description and fall back on printing the command
    spdlog::info(description.empty() ? command : description);

    FILE* pipe = popen(("(" + command + ") 2>&1").c_str(), "r");

    if (!pipe)
        return Err("[nixja-task] Could not start command: {}", command);

    // TODO: Prefix each line of the logs with [nixja-task]?
    std::string logs;
    char buffer[4096];

    while (fgets(buffer, sizeof(buffer), pipe))
        logs += buffer;

    const int status = pclose(pipe);

    if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return Err("[nixja-task] Command failed: {}\n{}", command, logs);

    if (!logs.empty())
        spdlog::info("{}", logs);

    return { };
}

Result<void> fixupPhase(
    const std::vector<StoreFile>& inputs,
    const std::vector<fs::path>& outputs) {
    std::set<fs::path> directories;

    for (const auto& input : inputs) {
        if (is_patchelf_compatible(input.source_store_path))
            directories.insert(input.source_store_path.parent_path());
    }

    for (const auto& output : outputs) {
        // Symlink outputs (e.g. CMake's `libfoo.so -> libfoo.so.1`) point at
        // files owned by another task, typically a read-only staged input
        // that was already patched when it was built. Never patch through them.
        if (TRY_EC(fs::is_symlink(output)))
            continue;

        // Relocatable object files are ELF too, but patchelf cannot patch
        // them. Only linked executables and shared objects have an rpath.
        if (!is_patchelf_compatible(output))
            continue;

        try {
            patchelf::ElfFile elf(output);

            for (const auto& directory : directories)
                elf.addRPath(directory.string());

            elf.save();
        } catch (const std::exception& error) {
            return Err(
                "Failed to patch ELF {}: {}",
                output.string(),
                error.what());
        }
    }

    return { };
}

Result<void> installPhase(
    const std::vector<fs::path>& outputs,
    const fs::path& build_relative) {

    const char* out_env = std::getenv("out");
    if (!out_env)
        return Err("[nixja-task] out is not set");

    const fs::path out = out_env;

    if (auto result = fs::create_directories(out); !result)
        return Err(
            "Cannot create output directory '{}': {}",
            out.string(),
            result.error().message());

    for (const auto& output : outputs) {
        const auto destination = out / (build_relative / output).lexically_normal();

        if (auto result = fs::create_directories(destination.parent_path()); !result)
            return Err(
                "Cannot create directory '{}': {}",
                destination.parent_path().string(),
                result.error().message());

        if (auto result = fs::copy_file(output, destination); !result)
            return Err(
                "Cannot install output '{}' to '{}': {}",
                output.string(),
                destination.string(),
                result.error().message());
    }

    return { };
}

Result<void> installPhonyOutputs(
    const std::vector<StoreFile>& inputs,
    const std::vector<fs::path>& outputs,
    const fs::path& build_relative) {

    const char* out_env = std::getenv("out");
    if (!out_env)
        return Err("[nixja-task] out is not set");
    const fs::path out = out_env;

    TRY_EC(fs::create_directories(out));

    for (const auto& output : outputs) {
        const auto relative = (build_relative / output).lexically_normal();
        // Match linkPhase's last-input-wins behavior for duplicate paths.
        const auto input = std::find_if(inputs.rbegin(), inputs.rend(), [&](const auto& file) {
            return file.file_relative.lexically_normal() == relative;
        });
        if (input == inputs.rend())
            return Err("[nixja-task] No input for phony output: {}", output.string());
        const auto destination = out / relative;
        TRY_EC(fs::create_directories(destination.parent_path()));
        TRY_EC(fs::copy_file(input->source_store_path, destination));
    }
    return { };
}

Result<void> nixja_task(
    const std::vector<std::string>& inputs,
    const std::vector<fs::path>& outputs,
    const fs::path& build_relative,
    const std::string& command,
    const std::string& description,
    const std::string& rspfile,
    const std::string& rspfile_content,
    const bool phony,
    const bool exec_only) {

    spdlog::debug("Build relative: {}", build_relative.string());
    spdlog::debug("Command: {}", command);

    std::vector<StoreFile> store_files;
    store_files.reserve(inputs.size());

    for (const auto& input : inputs)
        store_files.push_back(TRY(parseInput(input)));

    for (const auto& output : outputs)
        spdlog::debug("Expected output: {}", output.string());

    if (phony && exec_only)
        return Err("--phony and --exec-only are mutually exclusive");

    if (exec_only && !outputs.empty())
        return Err("--exec-only does not accept task outputs");

    if (phony)
        return installPhonyOutputs(
            store_files, outputs, build_relative);

    const char* nix_build_top_env = std::getenv("NIX_BUILD_TOP");
    if (!nix_build_top_env)
        return Err("[nixja-task] NIX_BUILD_TOP is not set. Are you in a derivation?\n");

    const fs::path source_root = TRY_EC(fs::current_path());

    spdlog::debug("Source root: {}", source_root.string());

    spdlog::debug("Starting link phase");
    TRY(linkPhase(
        store_files,
        source_root,
        build_relative));

    spdlog::debug("Starting build phase");
    TRY(buildPhase(
        store_files,
        outputs,
        source_root,
        build_relative,
        description,
        command,
        rspfile,
        rspfile_content));

    if (exec_only)
        return { };

    spdlog::debug("Starting fixup phase");
    TRY(fixupPhase(store_files, outputs));

    spdlog::debug("Starting install phase");
    TRY(installPhase(outputs, build_relative));

    return { };
}

int main(int argc, char* argv[]) {

    init_logging("nixja-task");

    std::vector<std::string> file_args;
    std::vector<char*> file_argv;
    if (argc == 3 && std::string_view(argv[1]) == "--args-file") {
        std::ifstream file(argv[2]);
        if (!file) {
            std::cerr << "Cannot open arguments file: " << argv[2] << '\n';
            return 1;
        }
        try {
            file_args = json::parse(file).get<std::vector<std::string>>();
        } catch (const json::exception& e) {
            std::cerr << "Invalid arguments file: " << e.what() << '\n';
            return 1;
        }
        file_argv.push_back(argv[0]);
        for (auto& arg : file_args)
            file_argv.push_back(arg.data());
        argc = static_cast<int>(file_argv.size());
        argv = file_argv.data();
    }

    /// Combine following block with nixja-scan-deps
    std::vector<std::string> inputs, outputs;

    std::vector<std::string>* current_list = nullptr;

    std::string description;
    std::string rspfile, rspfile_content;

    /// The Ninja working directory relative to project_root.
    fs::path build_relative = ".";
    bool phony = false;
    bool exec_only = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--")
            break;
        else if (arg == "--phony") {
            phony = true;
        } else if (arg == "--exec-only") {
            exec_only = true;
        } else if (arg == "-i") {
            current_list = &inputs;
        } else if (arg == "-o") {
            current_list = &outputs;
        } else if (arg == "-C") {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for -C\n";
                return 1;
            }
            build_relative = argv[++i];
        } else if (arg == "--rspfile" || arg == "--rspfile-content") {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << arg << '\n';
                return 1;
            }
            (arg == "--rspfile" ? rspfile : rspfile_content) = argv[++i];
        } else if (arg == "-d" || arg == "--description") {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << arg << '\n';
                return 1;
            }
            description = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Unknown flag: " << arg << '\n';
            return 1;
        } else if (current_list) {
            current_list->push_back(arg);
        } else {
            std::cerr << "Expected -i or -o before: " << arg << '\n';
            return 1;
        }
    }

    const std::string command = arguments_after_separator(argc, argv);

    std::vector<fs::path> output_paths;
    output_paths.reserve(outputs.size());

    for (const auto& output : outputs)
        output_paths.emplace_back(output);

    const auto result = nixja_task(
        inputs,
        output_paths,
        build_relative,
        command,
        description,
        rspfile,
        rspfile_content,
        phony,
        exec_only);

    if (!result) {
        std::cerr << result.error() << '\n';
        return 1;
    }

    return 0;
}
