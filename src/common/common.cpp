#include "common.hpp"

#include <cctype>
#include <filesystem>

#include <nix/store/derivations.hh>
#include <nix/store/globals.hh>
#include <nix/store/store-api.hh>

// macro conflict between spdlog and nix
#ifdef debug
#undef debug
#endif

#include <spdlog/spdlog.h>

#include <fmt/format.h>
#include <fmt/ranges.h>

extern char** environ;

namespace fs = std::filesystem;

std::string nixja_store_name(const std::string_view name, const std::string_view prefix) {
    std::string result(name);
    for (char& c : result) {
        const auto ch = static_cast<unsigned char>(c);
        if (!std::isalnum(ch) && std::string_view("+-._?=").find(c) == std::string_view::npos)
            c = '_';
    }
    if (prefix.empty())
        return result;
    const std::string prefix_with_separator = std::string(prefix) + "-";
    if (result.starts_with(prefix_with_separator))
        return result;
    return prefix_with_separator + result;
}

// A lot of the stuff should be still be exposed but as a one time function in
// nixja and nixja-scan-deps
Result<nix::StorePath> writeDerivation(
    const nix::ref<nix::Store>& store,
    const DerivationSpec& spec) {

    const std::string derivation_name = nixja_store_name(spec.name, spec.storeNamePrefix);

    const char* bash_env = std::getenv("NIXJA_BASH");

    if (!bash_env || !*bash_env)
        return Err("NIXJA_BASH must be set");

    /// Exact absolute path of bash
    const auto bash = std::string(bash_env);

    // TODO: Handle propagateBuildInputs, depsBuildBuild, depsBuildTarget, etc...
    // TODO: This specifically should be moved to nixja, at the top level then common should just be forwarding this along
    // via NIXJA_SOURCE

    const auto buildInputsEnv = std::getenv("buildInputs");
    const auto nativeBuildInputsEnv = std::getenv("nativeBuildInputs");

    spdlog::trace("Parsed buildInputs: {} and nativeBuildInputs: {}", buildInputsEnv, nativeBuildInputsEnv);

    /// Every path in nativeBuildInputs and buildInputs parsed and aggregated
    std::vector<std::string> buildInputs;
    for (const auto* value : { nativeBuildInputsEnv, buildInputsEnv }) {
        std::istringstream stream(value ? value : "");
        std::string input;
        while (stream >> input)
            buildInputs.push_back(input);
    }

    // Add the compiler and linker wrapper packages
    // $NIX_CC is the path to the compiler wrappers created by stdenv.mkDerivation
    // TODO: Move to seperate function and call once in nixja and nixja-scan-deps
    for (const auto* name : { "NIX_CC", "NIX_BINTOOLS" }) {
        if (const auto* value = std::getenv(name))
            buildInputs.emplace_back(value);
        else
            return Err("${} is not set", name);
    }

    // nativeBuildInputs and buildInputs with a bin/ directory. Having a bin/ directory means it
    // should be added ot the path
    // TODO: I think mkStandardDerivation already does something like this
    std::vector<std::string> inputBins;
    for (const auto& input : buildInputs) {
        if (!store->isInStore(input))
            return Err("Build input is outside the Nix store: {}", input);
        // TODO: check if the bin directory exists
        inputBins.push_back((fs::path(input) / "bin").string());
    }

    json env = json::object();

    // Forward the initialized Nix build environment to child derivations.
    for (char** entry = environ; *entry; ++entry) {
        const std::string_view variable(*entry);
        const auto separator = variable.find('=');
        if (separator != std::string_view::npos)
            env[std::string(variable.substr(0, separator))] = std::string(variable.substr(separator + 1));
    }

    if (!spec.extraEnv.is_null())
        env.update(spec.extraEnv);

    // Output paths belong to this derivation, not its parent.
    env.erase("out");
    env.erase("requiredSystemFeatures");

    for (const auto& output : spec.outputs)
        env.erase(output);

    for (const auto& variable : spec.unsetEnv)
        env.erase(variable);

    // Environment variables which are created by the nix derivation and probably
    // don't need to be passed along
    // TODO: Move this into nixja, since we don't need to check for grandchildren derivations
    for (const auto* variable : {
             "src",
             "srcs",
             "sourceRoot",
             "setSourceRoot",
             "unpackPhase",
             "unpackCmd",
             "preUnpack",
             "postUnpack",
             "dontUnpack",
             "patches",
             "patchFlags",
             "patchPhase",
             "prePatch",
             "postPatch",
             "dontPatch" })
        env.erase(variable);

    env["name"] = derivation_name;

    // paths directly from $buildInputs and $nativeBuildInputs
    const std::string input_path = fmt::format("{}", fmt::join(inputBins, ":"));
    env["PATH"] = (input_path.empty() ? "" : input_path + ":")
        + (spec.path.empty() ? "" : ":" + spec.path);

    env["buildPhase"] = spec.buildPhase;

    // TODO: I dont think a seperate installPhase is needed anymore.
    // Better to merge it into buildPhase
    env["installPhase"] = spec.installPhase;
    env["passAsFile"] = "installPhase " + (spec.extraEnv.is_object() ? spec.extraEnv.value("passAsFile", std::string { }) : std::string { });
    env["outputs"] = fmt::format("{}", fmt::join(spec.outputs, " "));

    // TODO: Check the case where it doesn't submit outputs
    // I think it always submits outputs
    if (spec.submitOutputs)
        env["requiredSystemFeatures"] = "builder-rpc-v0";

    json outputs = json::object();
    for (const auto& name : spec.outputs) {
        if (!spec.submitOutputs)
            env[name] = nix::hashPlaceholder(name);
        outputs[name] = { { "method", spec.outputMethod }, { "hashAlgo", "sha256" } };
    }

    json inputSrcs = json::array({ });

    for (const auto& input : buildInputs) {
        const auto [root, subpath] = store->toStorePath(input);
        inputSrcs.push_back(std::string(root.to_string()));
    }

    for (const auto& input : spec.inputSrcs)
        inputSrcs.push_back(input);

    const json drv = {
        { "name", derivation_name },
        /// TODO: support other systems
        { "system", "x86_64-linux" },
        { "builder", bash },
        { "version", 4u },
        {
            "args",
            // TODO: Only append the phase var if its not empty
            // alternatively this shall be removed if we combine into buildPhase
            // BUG: No error if buildPhase and installPhase are empty
            json::array({ "-e", "-c", "eval \"$buildPhase\"; . \"$installPhasePath\"" }),
        },
        { "env", env },
        { "inputs", {
                        { "srcs", inputSrcs },
                        { "drvs", spec.inputDrvs },
                    } },
        { "outputs", outputs },
    };

    /// The nix derivation
    // TODO: Write derivation file directly, instead of converting from json
    // TODO: Think about inlining this into next line
    const auto derivation = nix::derivation::parseJsonAndValidate(*store, drv);

    /// The store path of Derivation
    const auto store_path = store->writeDerivation(derivation);

    spdlog::debug("Writing derivation too /nix/store/{}", store_path.to_string());

    return store_path;
}

std::string arguments_after_separator(int argc, char* argv[]) {
    std::ostringstream result;
    bool after_separator = false;

    for (int i = 1; i < argc; ++i) {
        if (!after_separator) {
            after_separator = std::string_view(argv[i]) == "--";
            continue;
        }

        if (result.tellp() > 0)
            result << ' ';
        result << argv[i];
    }

    return result.str();
}

static std::string shell_quote(std::string_view value) {
    std::string result = "'";
    for (char c : value)
        result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
}

std::string make_task_arguments(const TaskSpec& spec) {
    std::vector<std::string> args { "-i" };

    for (const auto& input : spec.inputs)
        args.push_back(input.source_store_path.string() + ":" + input.file_relative.string());
    args.push_back("-o");

    for (const auto& output : spec.outputs)
        args.push_back(output.string());
    args.insert(args.end(), { "-C", spec.build_relative.string() });

    for (const auto& directory : spec.directories)
        args.insert(args.end(), { "--directory", directory.string() });

    if (spec.phony)
        args.push_back("--phony");

    if (spec.exec_only)
        args.push_back("--exec-only");

    if (!spec.description.empty())
        args.insert(args.end(), { "-d", spec.description });
    if (!spec.rspfile.empty())
        args.insert(args.end(), { "--rspfile", spec.rspfile, "--rspfile-content", spec.rspfile_content });
    args.insert(args.end(), { "--", spec.command });
    return json(args).dump();
}

std::string make_task_command(const TaskSpec& spec, const fs::path& task_command) {
    return fmt::format("mkdir -p {0} && cd {0} && {1} --args-file \"$nixjaTaskArgsPath\"", shell_quote(spec.source_root.string()), shell_quote(task_command.string()));
}

bool is_within(const fs::path& path, const fs::path& root) {
    const auto relative = path.lexically_normal()
                              .lexically_relative(root.lexically_normal());

    return !relative.empty()
        && !relative.is_absolute()
        && *relative.begin() != "..";
}

Result<fs::path> normalize_path(
    const fs::path& path,
    const fs::path& source_root,
    const fs::path& build_root,
    const nix::ref<nix::Store>& store) {

    if (path.empty())
        return Err("Cannot normalize an empty path");

    const auto absolute = (build_root / path).lexically_normal();

    if (store->isInStore(absolute.string()))
        return absolute;

    if (!is_within(absolute, source_root))
        return Err(
            "Path is outside source root and Nix store: {}",
            absolute.string());

    return absolute.lexically_relative(build_root);
}

Result<void> validate_input_path(
    const fs::path& path,
    const fs::path& source_root,
    const fs::path& build_root,
    const nix::ref<nix::Store>& store) {

    const auto absolute = build_root / path;

    std::error_code ec;
    const auto canonical_root = fs::canonical(source_root, ec);
    if (ec)
        return Err("Cannot resolve source root '{}': {}", source_root.string(), ec.message());

    const auto canonical = fs::canonical(absolute, ec);

    if (ec)
        return Err(
            "Cannot resolve input path '{}': {}",
            absolute.string(),
            ec.message());

    if (!is_within(canonical, canonical_root)
        && !store->isInStore(canonical.string()))
        return Err(
            "Input resolves outside source root and Nix store: {} -> {}",
            absolute.string(),
            canonical.string());

    return { };
}

Result<void> validate_output_path(
    const fs::path& path,
    const fs::path& source_root,
    const fs::path& build_root,
    const nix::ref<nix::Store>& store) {

    const auto absolute = build_root / path;

    if (store->isInStore(absolute.string()))
        return Err(
            "Output cannot be in the Nix store: {}",
            absolute.string());

    std::error_code ec;
    const auto canonical_root = fs::canonical(source_root, ec);
    if (ec)
        return Err("Cannot resolve source root '{}': {}", source_root.string(), ec.message());
    const auto status = fs::symlink_status(absolute, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return Err("Cannot inspect output path '{}': {}", absolute.string(), ec.message());
    if (fs::is_symlink(status)) {
        (void)fs::canonical(absolute, ec);
        if (ec)
            return Err("Cannot resolve output symlink '{}': {}", absolute.string(), ec.message());
    }
    ec.clear();
    const auto canonical = fs::weakly_canonical(absolute, ec);

    if (ec)
        return Err(
            "Cannot resolve output path '{}': {}",
            absolute.string(),
            ec.message());

    if (store->isInStore(canonical.string()))
        return Err(
            "Output resolves into the Nix store: {}",
            canonical.string());

    if (!is_within(canonical, canonical_root))
        return Err(
            "Output resolves outside source root: {}",
            canonical.string());

    if (canonical == canonical_root)
        return Err("Output cannot be the source root");

    return { };
}

Result<void> add_input_to_store(
    const fs::path& path,
    const nix::ref<nix::Store>& store,
    const fs::path& source_root,
    const fs::path& build_root,
    TaskInputs& inputs,
    StoreFileCache& cache) {

    TRY(validate_input_path(
        path, source_root, build_root, store));

    const auto absolute = (build_root / path).lexically_normal();

    if (store->isInStore(absolute.string())) {
        auto cached = cache.store_paths.find(absolute);
        if (cached == cache.store_paths.end()) {
            const auto [root, subpath] = store->toStorePath(absolute.string());
            cached = cache.store_paths.emplace(absolute, store->printStorePath(root)).first;
        }
        inputs.store_paths.insert(cached->second);
        return { };
    }

    // Early exit if we've already added this file to the store
    if (!inputs.visited.insert(absolute).second)
        return { };

    try {
        if (const auto cached = cache.files.find(absolute); cached != cache.files.end()) {
            inputs.files.push_back(cached->second);
            return { };
        }
        const auto resolved = fs::canonical(absolute);
        // Check if it’s in the store. If it is then we separate the nix store path and
        // the sub path and if the nix store path matches the sub math then it’s a top
        // level object
        bool is_store_object = false;
        if (store->isInStore(resolved.string())) {
            const auto [root, subpath] = store->toStorePath(resolved.string());
            is_store_object = resolved == fs::path(store->printStorePath(root));
        }
        const auto stored = is_store_object
            ? resolved
            : fs::path(store->printStorePath(store->addToStore(
                  nixja_store_name(absolute.filename().string(), "nixja-scan-deps"),
                  nix::makeFSSourceAccessor(resolved),
                  nix::ContentAddressMethod::Raw::NixArchive)));

        // Add it to our input files
        const StoreFile file {
            .source_store_path = stored,
            .file_relative = absolute.lexically_relative(source_root),
        };
        cache.files.emplace(absolute, file);
        inputs.files.push_back(file);

        return { };

    } catch (const std::exception& error) {
        /// TODO: figure what here might throw
        return Err(
            "Failed to import dependency '{}': {}",
            absolute.string(),
            error.what());
    }
}
