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

/// TODO: think about moving this out of the header file
Result<nix::Derivation> buildDerivation(
    const nix::ref<nix::Store>& store,
    const DerivationSpec& spec) {

    const std::string derivation_name = nixja_store_name(spec.name, spec.storeNamePrefix);

    /// Exact absolute path of bash
    const auto bash = TRY(parse_which("bash", store));

    // TODO: Handle propagateBuildInputs, depsBuildBuild, depsBuildTarget, etc...
    // TODO: This specifically should be moved to nixja-gen, at the top level then common should just be forwarding this along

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
    for (const auto* name : { "NIX_CC", "NIX_BINTOOLS" }) {
        if (const auto* value = std::getenv(name))
            buildInputs.emplace_back(value);
        else
            return Err("${} is not set", name);
    }

    // nativeBuildInputs and buildInputs with a bin/ directory. Having a bin/ directory means it
    // should be added ot the path
    std::vector<std::string>
        inputBins;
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

    env["name"] = derivation_name;

    // paths directly from $buildInputs and $nativeBuildInputs
    const std::string input_path = fmt::format("{}", fmt::join(inputBins, ":"));
    env["PATH"] = (input_path.empty() ? "" : input_path + ":")
        + (spec.path.empty() ? "" : ":" + spec.path);

    env["buildPhase"] = spec.buildPhase;
    env["installPhase"] = spec.installPhase;
    env["outputs"] = fmt::format("{}", fmt::join(spec.outputs, " "));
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
        /// TODO: other symstems
        { "system", "x86_64-linux" },
        { "builder", (bash / "bin" / "bash").string() },
        { "version", 4u },
        {
            "args",
            // TODO: Only append the phase var if its not empty
            json::array({ "-e", "-c", "eval \"$buildPhase\"; eval \"$installPhase\"" }),
        },
        { "env", env },
        { "inputs", {
                        { "srcs", inputSrcs },
                        { "drvs", spec.inputDrvs },
                    } },
        { "outputs", outputs },
    };

    return nix::derivation::parseJsonAndValidate(*store, drv);
}

Result<nix::StorePath> writeDerivation(
    const nix::ref<nix::Store>& store,
    const DerivationSpec& spec) {

    const auto derivation = TRY(buildDerivation(store, spec));
    const auto store_path = store->writeDerivation(derivation);

    spdlog::debug("Writing derivation too /nix/store/{}", store_path.to_string());

    return store_path;
}

std::string exec(const char* cmd) {
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd, "r"), pclose);
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

Result<fs::path> parse_which(
    const std::string& cmd,
    const nix::ref<nix::Store>& store) {
    // TODO: check if path exists
    // also just better error handling

    std::string output = exec(fmt::format("which {}", cmd).c_str());
    const auto end = output.find_last_not_of(" \t\r\n");
    if (end == std::string::npos)
        return Err("Could not find '{}' on PATH.", cmd);
    output.erase(end + 1);

    const auto path = fs::path(output).parent_path().parent_path();
    try {
        const auto store_path = store->parseStorePath(path.string());
        if (!store->isValidPath(store_path))
            return Err("The store path: '{}' does not lie in the Nix store.", store_path.to_string());
    } catch (const std::exception& error) {
        return Err("Could not parse '{}' for '{}' as a store path: {}", path.string(), cmd, error.what());
    }

    return path;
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

std::string make_task_command(const TaskSpec& spec, const fs::path& task_command) {

    std::string inputs;
    for (const auto& input : spec.inputs)
        inputs += shell_quote(
                      input.source_store_path.string() + ":" + input.file_relative.string())
            + " ";

    std::string symlinks;
    for (const auto& link : spec.symlinks)
        symlinks += shell_quote(link.target.string() + ":" + link.path.string()) + " ";

    std::string outputs;
    for (const auto& output : spec.outputs)
        outputs += shell_quote(output.string()) + " ";

    return fmt::format(
        "mkdir -p {0} && cd {0} && {1} "
        "-i {2} -l {9} -o {3} -C {4}{5}{6}{7} -- {8}",
        shell_quote(spec.source_root.string()),
        shell_quote(task_command.string()),
        inputs,
        outputs,
        shell_quote(spec.build_relative.string()),
        spec.phony ? " --phony" : "",
        spec.exec_only ? " --exec-only" : "",
        spec.description.empty()
            ? ""
            : fmt::format(" -d {}", shell_quote(spec.description)),
        shell_quote(spec.command),
        symlinks);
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
    TaskInputs& inputs) {

    TRY(validate_input_path(
        path, source_root, build_root, store));

    const auto absolute = (build_root / path).lexically_normal();

    if (store->isInStore(absolute.string())) {
        const auto [root, subpath] = store->toStorePath(absolute.string());
        inputs.store_paths.insert(store->printStorePath(root));
        return { };
    }

    // Early exit if we've already added this file to the store
    if (!inputs.visited.insert(absolute).second)
        return { };

    try {
        const auto resolved = fs::canonical(absolute);
        fs::path pending = absolute.lexically_relative(source_root);
        fs::path current = source_root;
        std::unordered_set<fs::path> followed;
        while (!pending.empty()) {
            auto part = pending.begin();
            const auto component = *part++;
            fs::path remainder;
            for (; part != pending.end(); ++part)
                remainder /= *part;
            pending = remainder;
            current = (current / component).lexically_normal();
            std::error_code ec;
            const auto status = std::filesystem::symlink_status(current, ec);
            if (ec)
                return Err("Cannot inspect input '{}': {}", current.string(), ec.message());
            if (!std::filesystem::is_symlink(status))
                continue;
            const auto target = std::filesystem::read_symlink(current, ec);
            if (ec)
                return Err("Cannot read input symlink '{}': {}", current.string(), ec.message());
            if (target.is_absolute())
                break;
            if (!followed.insert(current).second)
                return Err("Symlink cycle in input '{}'", absolute.string());
            inputs.symlinks.push_back({ target, current.lexically_relative(source_root) });
            const auto target_path = current.parent_path() / target;
            const auto next = (pending.empty() ? target_path : target_path / pending).lexically_normal();
            if (!is_within(next, source_root))
                return Err("Input symlink escapes source root: {}", current.string());
            pending = next.lexically_relative(source_root);
            current = source_root;
        }
        const auto stored = store->isInStore(resolved.string())
            ? resolved
            : fs::path(store->printStorePath(store->addToStore(
                  nixja_store_name(absolute.filename().string(), "nixja-scan-deps"),
                  nix::makeFSSourceAccessor(resolved),
                  nix::ContentAddressMethod::Raw::NixArchive)));

        // Add it to our input files
        const auto workspace_path = (pending.empty() ? current : current / pending).lexically_normal();
        inputs.files.push_back({
            .source_store_path = stored,
            .file_relative = workspace_path.lexically_relative(source_root),
        });

        return { };

    } catch (const std::exception& error) {
        /// TODO: figure what here might throw
        return Err(
            "Failed to import dependency '{}': {}",
            absolute.string(),
            error.what());
    }
}
