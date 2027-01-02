#pragma once

#include <concepts>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <fmt/format.h>
#include <nix/store/store-api.hh>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// Move this Rustify stuff into a seperate github project
template <typename T, typename E = std::string>
using Result = std::expected<T, E>;

template <typename T>
struct IsResult : std::false_type { };

template <typename T, typename E>
struct IsResult<std::expected<T, E>> : std::true_type { };

inline std::unexpected<std::string> Err(std::string message) {
    return std::unexpected<std::string> { std::move(message) };
}

inline std::unexpected<std::string> Err(const std::string_view message) {
    return Err(std::string { message });
}

inline std::unexpected<std::string> Err(const char* message) {
    return Err(std::string_view { message });
}

template <typename T>
    requires(!std::convertible_to<T, std::string_view> && !IsResult<std::remove_cvref_t<T>>::value)
inline auto Err(T&& value) {
    return std::unexpected<std::decay_t<T>> { std::forward<T>(value) };
}

template <typename T, typename E>
inline auto Err(const std::expected<T, E>& result) {
    return std::unexpected<E> { result.error() };
}

template <typename T, typename E>
inline auto Err(std::expected<T, E>&& result) {
    return std::unexpected<E> { std::move(result.error()) };
}

template <typename... Args>
inline std::unexpected<std::string> Err(
    const fmt::format_string<Args...> format,
    Args&&... args) {
    return Err(fmt::format(format, std::forward<Args>(args)...));
}

template <typename T, typename E>
decltype(auto) unwrap_result(std::expected<T, E>& result) {
    if constexpr (std::is_void_v<T>) {
        result.value();
    } else {
        return std::move(result.value());
    }
}

// a Result or return its error
// Equivalent to `?` in RUST
// https://www.reddit.com/r/cpp/comments/e1pdds/simplifying_stdexpected_error_handling_with_an/
#define TRY(expr) ({                                                               \
    auto&& _result = (expr);                                                       \
    if (!_result)                                                                  \
        return Err(fmt::format("{}:{}: {}", __FILE__, __LINE__, _result.error())); \
    unwrap_result(_result);                                                        \
})

// Propagate an expected_fs result into a Result with a string error.
#define TRY_EC(expr) ({                                                                     \
    auto&& result = (expr);                                                                 \
    if (!result)                                                                            \
        return Err(fmt::format("{}:{}: {}", __FILE__, __LINE__, result.error().message())); \
    unwrap_result(result);                                                                  \
})

struct DerivationSpec {
    std::string name;
    /// Namespace for store objects created by the executable producing this derivation.
    std::string storeNamePrefix = "nixja";

    /// Additional PATH entries, appended after the core packages.
    std::string path;

    /// TODO: set defaults

    std::string buildPhase;
    std::string installPhase;

    /// `nar` or `text`
    std::string outputMethod;

    bool submitOutputs = false;

    /// Names of the derivation outputs.
    std::vector<std::string> outputs = { "out" };

    json inputSrcs = json::array();
    json inputDrvs = json::object();

    /// Parent environment variables that should not affect this derivation.
    std::vector<std::string> unsetEnv;

    /// TODO: Currently this is unused
    json extraEnv;
};

struct StoreFile {
    /// The path of the file in the nix store
    std::filesystem::path source_store_path;

    /// The path of the the file relative to the source root
    std::filesystem::path file_relative;
};

struct TaskSpec {
    std::vector<StoreFile> inputs;

    /// Directories to create relative to the source root.
    std::vector<std::filesystem::path> directories;

    std::vector<std::filesystem::path> outputs;

    /// Absolute source root. Inputs are linked under it, and the command runs
    /// from `source_root / build_relative`. nixja always runs inside a
    /// derivation, so this path is identical in every nested sandbox.
    std::filesystem::path source_root;

    /// The relative build directory which command is run from
    std::filesystem::path build_relative = ".";

    /// The command to run
    std::string command;

    /// The ninja provided description. Printed by `nixja-task` at run time.
    std::string description;

    std::string rspfile;
    std::string rspfile_content;

    bool phony = false;

    /// Exec only runs on the assumption that something else will handle the install phase.
    bool exec_only = false;
};

// TODO: I don't think we need both make_task_command and make_task_arguments

/// Generate the `nixja-task` command for a TaskSpec.
std::string make_task_command(const TaskSpec& spec, const std::filesystem::path& task_command);

/// Generate the json dump file for the arguments to be passed to `nixja-task`
std::string make_task_arguments(const TaskSpec& spec);

/// Build a derivation and write it to the nix store. The return is the path in the store.
Result<nix::StorePath> writeDerivation(
    const nix::ref<nix::Store>& store,
    const DerivationSpec& spec);

/// Converts a name to stomething we can do the nix store. This includes converting `/` to `_`,
/// and adding the prefix to the name
std::string nixja_store_name(std::string_view name, std::string_view prefix);

/// Outputs everything after the `--` in the command
/// TODO: Combine more efficiently with other cmd line parsing
std::string arguments_after_separator(int argc, char* argv[]);

/// Determine whether one path is lexically contained within another.
bool is_within(const std::filesystem::path& path, const std::filesystem::path& root);

struct TaskInputs {
    /// TODO: I could combine store_paths and files maybe

    /// StoreFiles that will be passed onto nixja-task
    std::vector<StoreFile> files;

    /// Store Paths that shall be used for input.srcs
    std::unordered_set<std::string> store_paths;

    /// The set of visited paths
    std::unordered_set<std::filesystem::path> visited;
};

/// Successful imports shared by tasks within one build or scan.
struct StoreFileCache {
    std::unordered_map<std::filesystem::path, StoreFile> files;
    std::unordered_map<std::filesystem::path, std::string> store_paths;
};

/// Import a validated local input, resolving symlinks to their targets.
Result<void> add_input_to_store(
    const std::filesystem::path& dependency,
    const nix::ref<nix::Store>& store,
    const std::filesystem::path& source_root,
    const std::filesystem::path& dependency_root,
    TaskInputs& inputs,
    StoreFileCache& cache);

/// Normalize a path to either:
/// - a relative path from build_root to a location under source_root
/// - an absolute Nix store path
///
/// Does not check existence.
/// Returns a path relative to `build_root`
Result<std::filesystem::path> normalize_path(
    const std::filesystem::path& path,
    const std::filesystem::path& source_root,
    const std::filesystem::path& build_root,
    const nix::ref<nix::Store>& store);

/// Validate an existing, normalized input path.
Result<void> validate_input_path(
    const std::filesystem::path& path,
    const std::filesystem::path& source_root,
    const std::filesystem::path& build_root,
    const nix::ref<nix::Store>& store);

/// Validate a normalized output path.
/// Does not require the output to exist.
Result<void> validate_output_path(
    const std::filesystem::path& path,
    const std::filesystem::path& source_root,
    const std::filesystem::path& build_root,
    const nix::ref<nix::Store>& store);
