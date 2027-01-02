#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fmt/ranges.h>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include <fmt/format.h>
#include <nlohmann/json.hpp>

#include <nix/store/downstream-placeholder.hh>
#include <nix/store/globals.hh>
#include <nix/store/store-api.hh>
#include <nix/store/store-open.hh>
#include <nix/store/submit-store.hh>
#include <nix/util/serialise.hh>
#include <nix/util/source-accessor.hh>

// macro conflict between spdlog and nix
#ifdef debug
#undef debug
#endif

#include <spdlog/spdlog.h>

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Driver/Action.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <clang/Frontend/CompilerInstance.h>

#include <llvm/ADT/SmallVector.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/TargetParser/Host.h>

#include "common.hpp"
#include "nixja.hpp"

#include "disk_interface.h"
#include "graph.h"
#include "manifest_parser.h"
#include "state.h"

namespace fs = expected_fs;

using json = nlohmann::json;

// TODO: Clarify how each field is used
// TODO: Check if I need the full thing
struct Derivation {

    // TODO: instead of using all this. We should really set the input.drvs
    //
    // const nix::StorePath wrapper_drv =
    //     store->parseStorePath("/nix/store/<hash>-main_o.drv.drv");
    //
    // const auto generated_drv =
    //     nix::DownstreamPlaceholder::unknownCaOutput(wrapper_drv, "out");
    //
    // const std::string main_o_out =
    //     nix::DownstreamPlaceholder::unknownDerivation(generated_drv, "out")
    //         .render();

    bool generates_drv;
    std::string output_name = "out";

    /// Store-file name, used in serialized derivation input maps.
    std::string derivation_path;

    /// Absolute store path, used when rendering Nix expressions.
    std::string derivation_store_path;

    /// Output path, including the downstream placeholder for dynamic derivations.
    std::string output_path;
};

/// Represents a Ninja node that has been added to the nix store
struct StoreNode {
    /// The normalized path relative to source_root
    /// TODO: Not entirely sure we need to track this
    fs::path path;

    /// The path in the nix store
    fs::path store_path;
};

using NodeCache = std::unordered_map<Node*, StoreNode>;

/// Produced inputs may not exist until their producing edge has run.
Result<fs::path> normalize_node_input(
    const Node* node,
    const BuildContext& ctx) {
    const auto& store = ctx.store;
    const auto& source_root = ctx.source_root;
    const auto& build_root = ctx.build_root;
    const auto path = TRY(normalize_path(node->path(), source_root, build_root, store));

    // If the node is an output of a edge
    if (node->in_edge())
        TRY(validate_output_path(path, source_root, build_root, store));

    // Otherwise the node is a source file
    else
        TRY(validate_input_path(path, source_root, build_root, store));
    return path;
}

// Dynamic derivation outputs must end in .drv. Keep the Ninja output
// recognizable and include the edge id to prevent sanitized-name collisions.
std::string batch_output_name(const Edge* edge) {
    std::string name = edge->outputs_.front()->path();
    for (char& c : name) {
        const auto ch = static_cast<unsigned char>(c);
        if (!std::isalnum(ch) && c != '_' && c != '-')
            c = '_';
    }
    return fmt::format("output_{}_{}.drv", name, edge->id_);
}

/// This function parses a compilation command using the LLVM TOKENIZER.
/// It returns a list of the include paths and the library paths.
/// TODO: Check if paths exist
std::unordered_set<std::string> parseCompileCommand(const std::string& command) {

    /// Parse the command into a vector of char*
    llvm::BumpPtrAllocator allocator;
    llvm::StringSaver saver(allocator);
    llvm::SmallVector<const char*> args;
    llvm::cl::TokenizeGNUCommandLine(command, saver, args);

    std::unordered_set<std::string> paths;

    constexpr std::string_view options[] = {
        "-isystem",
        "-idirafter",
        "-iquote",
        "-I",
        "-L",
    };

    for (size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg(args[i]);

        for (const auto option : options) {
            // Handle -X <path>
            if (arg == option) {
                if (i + 1 < args.size())
                    paths.emplace(args[++i]);

                break;
            }

            // Handle -X<path>
            if (arg.starts_with(option) && arg.size() > option.size()) {
                paths.emplace(arg.substr(option.size()));
                break;
            }
        }
    }

    return paths;
}

bool is_compile_command(clang::driver::Driver& driver, llvm::ArrayRef<const char*> args) {
    if (args.empty() || !args.front())
        return false;

    // The Clang driver interprets argv as compiler arguments regardless of
    // argv[0]; do not mistake arbitrary programs that take source paths for
    // compiler invocations.
    const std::string executable = fs::path(args.front()).filename().string();

    /// TODO: Regex is a bad way of doing it
    static const std::regex compiler_name(
        R"((?:.+-)?(?:clang(?:\+\+)?|gcc|g\+\+|cc|c\+\+)(?:-[0-9]+(?:\.[0-9]+)*)?)");
    if (!std::regex_match(executable, compiler_name))
        return false;

    driver.setCheckInputsExist(false);

    std::unique_ptr<clang::driver::Compilation> C(
        driver.BuildCompilation(args));

    if (!C || C->containsError())
        return false;

    size_t compiler_jobs = 0;
    for (const auto& job : C->getJobs()) {
        const auto& job_args = job.getArguments();
        if (!job_args.empty() && std::string_view(job_args.front()) == "-cc1")
            ++compiler_jobs;
    }
    return compiler_jobs == 1;
}

// Phony processing
// Original graph                  Expanded graph
//
//   a.o     b.o                     a.o     b.o
//     \     /                         \     /
//      \   /                           \   /
//     objects (phony)                   hello
//         |
//     prepare (phony)
//         |
//       hello

/**
 * @brief Creates a Nix derivation for a Ninja build edge.
 *
 * @param edge The Ninja build edge to process.
 * @param spec The initial specification for the Nix derivation.
 * @param generates_drv Whether the derivation generates another derivation.
 * @param source_store_path The source root's path in the Nix store.
 * @param store The Nix store used to create the derivation.
 * @param[out] edge_map Maps Ninja edge IDs to their generated derivations.
 * @return Success or an error if derivation creation fails.
 */
Result<void> create_derivation(
    // TODO: Combine edge with batch below
    const Edge* edge,
    const DerivationSpec& spec,
    const bool generates_drv,
    const nix::ref<nix::Store> store,
    std::vector<Derivation>& edge_map,
    const std::vector<const Edge*>& batch = { }) {

    // processing a edge means creating a drv file for it

    const fs::path nixja_scan_deps_path = NIXJA_SCAN_DEPS_PATH;
    const fs::path nixja_task_path = NIXJA_TASK_PATH;

    // Collect source inputs.
    // TODO: Why am I copying here?
    std::vector<std::string> inputSrcs = spec.inputSrcs;

    inputSrcs.push_back(nixja_scan_deps_path.parent_path().parent_path().filename().string());
    inputSrcs.push_back(nixja_task_path.parent_path().parent_path().filename().string());

    // TODO: Remove this line, we should rename batch to edges
    const std::vector<const Edge*> edges = batch.empty() ? std::vector<const Edge*> { edge } : batch;

    /// Corresponds to the derivations input.drvs
    json inputDrvs = json::object();

    // Each edge gets the entire closure, not just its immediate inputs
    // Meson lists libraries behind order-only .symbols dependencies, so they are not direct inputs
    // but they still need to be tracked and parsed so nixja-task can find them.
    for (const Edge* current : edges) {
        InputsCollector collector;
        collector.VisitNode(current->outputs_.front());
        for (const Node* node : collector.inputs()) {
            const Edge* producer = node->in_edge();

            // If the node does not have a producer then its a source file, so we skip it.
            if (!producer || producer->is_phony())
                continue;

            // The producer's derivation
            const auto& derivation = edge_map[producer->id_];

            auto& input = inputDrvs[derivation.derivation_path];

            // If it doesn't exist then we create it. The only reason it would exist is if the derivation
            // outputs multiple nodes, and this is the second+ node we need.
            if (input.is_null())
                input = {
                    { "dynamicOutputs", json::object() },
                    { "outputs", json::array() }
                };

            const std::string& output = derivation.output_name;

            if (std::find(input["outputs"].begin(), input["outputs"].end(), output) == input["outputs"].end())
                input["outputs"].push_back(output);

            // For dynamic edges, where the we need to run the scanner
            if (derivation.generates_drv)
                input["dynamicOutputs"][output] = {
                    { "dynamicOutputs", json::object() },
                    { "outputs", json::array({ "out" }) }
                };
        }
    }

    // TODO: Why am I making a copy of spec? The copy should be made at input.
    auto completeSpec = spec;
    completeSpec.inputSrcs = inputSrcs;
    completeSpec.inputDrvs = inputDrvs;

    const auto drv_path = TRY(writeDerivation(store, completeSpec));

    for (const Edge* current : edges) {
        /// Name is the output name (by default this is `out`)
        const std::string name = batch.empty() ? "out" : batch_output_name(current);

        /// For static edges this is the final output path. But for dynamic edges this is the derivation path
        /// that build the final output
        const auto ca_output = nix::DownstreamPlaceholder::unknownCaOutput(
            drv_path,
            name);

        /// This is the output path of the derivation
        const std::string output_path = generates_drv
            ? nix::DownstreamPlaceholder::unknownDerivation(ca_output, "out").render()
            : ca_output.render();

        /// Create the derivation and add it to the edge map
        edge_map[current->id_] = Derivation {
            .generates_drv = generates_drv,
            .output_name = name,
            .derivation_path = std::string(drv_path.to_string()),
            .derivation_store_path = store->printStorePath(drv_path),
            .output_path = output_path,
        };
    }

    return { };
};

/// This is an abstraction that handles compilation edges, static edges and dynamic edges.
struct ProcessedEdge {
    std::vector<fs::path> inputs;
    std::vector<fs::path> outputs;
    std::vector<StoreFile> generated_inputs;
    std::unordered_set<std::string> store_inputs;
    std::string command;
};

Result<ProcessedEdge> process_edge(
    const Edge* edge,
    const BuildContext& ctx,
    const std::vector<Derivation>& edge_map) {

    ProcessedEdge result;

    const auto& store = ctx.store;

    // Generated headers can be hidden behind CMake's phony order-only
    // dependencies, so stage the full input closure for the scanner.
    // TODO: Check that this isn't redundant with what happens in create_derivation
    InputsCollector collector;
    collector.VisitNode(edge->outputs_.front());
    for (const Node* input : collector.inputs()) {
        const Edge* producer = input->in_edge();
        if (producer && producer->is_phony())
            continue;

        const auto path = TRY(normalize_node_input(input, ctx));

        // CMake uses the build directory itself as an order-only marker
        // behind a phony edge. The task creates this directory directly.
        // If the input is `.` then we skip it. CMake does this for some reason.
        if (path == "." && !producer)
            continue;

        result.inputs.push_back(path);

        if (producer) {

            // Otherwise a previous build edge / derivation produced it, and so
            // we need to obtain the output path of the derivation.
            // In other words this is a output path of another edge and has not been built yet
            const auto destination = (ctx.build_relative / path).lexically_normal();
            result.generated_inputs.emplace_back(
                fs::path(edge_map[producer->id_].output_path) / destination, destination);

            // A phony edge does not create its named output. Its result consists
            // of the real files produced by the edges behind the alias.
            if (edge->is_phony()
                && std::find(result.outputs.begin(), result.outputs.end(), path) == result.outputs.end())
                result.outputs.push_back(path);

        }

        // Its already in the nix store
        else if (path.is_absolute()) {
            const auto [root, subpath] = store->toStorePath(path.string());
            result.store_inputs.insert(fs::path(store->printStorePath(root)).filename().string());
        }
    }

    for (const auto* output : edge->is_phony() ? std::vector<Node*> { } : edge->outputs_) {
        const auto path = TRY(normalize_path(
            output->path(),
            ctx.source_root,
            ctx.build_root,
            store));

        TRY(validate_output_path(path, ctx.source_root, ctx.build_root, store));
        result.outputs.push_back(path);
    }

    result.command = edge->EvaluateCommand();
    return result;
}

/// Static edges are not scanned for additional dependencies.
Result<void> process_static_edge(
    const Edge* edge,
    const BuildContext& ctx,
    const std::string& source_store_path,
    const std::vector<fs::path>& build_directories,
    std::vector<Derivation>& edge_map) {

    // TODO: Inline the following:
    const auto& store = ctx.store;
    const auto& source_root = ctx.source_root;
    const auto& build_root = ctx.build_root;
    const auto& build_relative = ctx.build_relative;
    // processing a edge means creating a drv file for it

    // Determine derivation name.
    const auto name = fs::path(edge->outputs_.front()->path()).filename().string();

    std::string derivationName = name;
    std::replace(
        derivationName.begin(),
        derivationName.end(),
        '.',
        '_');

    TaskSpec task_spec;
    task_spec.phony = edge->is_phony();

    if (!task_spec.phony)
        task_spec.directories = build_directories;

    const char* env = std::getenv("NIXJA_STATIC_FULL_SOURCE");

    const bool has_depfile = !edge->GetBinding("depfile").empty();

    if (has_depfile)
        spdlog::warn(
            "Non-compilation edge {} ({}) has a depfile; falling back to full source tree",
            edge->id_,
            edge->outputs_.front()->path());

    const bool full_source = (env && std::string_view(env) != "0") || has_depfile;

    if (full_source && !task_spec.phony)
        task_spec.inputs.push_back({ source_store_path, "." });

    task_spec.description = edge->GetBinding("description");
    task_spec.rspfile = edge->GetUnescapedRspfile();
    task_spec.rspfile_content = edge->GetBinding("rspfile_content");

    /// Tracks source files (ie: files that already exist and don't need to be created by
    /// a ninja edge). These files are then added to the store and then inputSrcs. They are
    /// also passed along as inputs to `nixja-task`.
    const auto processed = TRY(process_edge(edge, ctx, edge_map));
    auto generated = processed.generated_inputs.begin();

    TaskInputs inputs;

    for (const auto& path : processed.inputs) {
        const auto destination = (build_relative / path).lexically_normal();

        if (generated != processed.generated_inputs.end()
            && generated->file_relative == destination) {

            inputs.files.push_back(*generated++);

        } else {
            // If this file has no producer then its a source file and
            // needs to be added to the store.
            TRY(add_input_to_store(
                path,
                store,
                source_root,
                build_root,
                inputs));
        }
    }

    task_spec.inputs.insert(
        task_spec.inputs.end(),
        inputs.files.begin(),
        inputs.files.end());

    for (const auto& path : processed.outputs)
        if (std::find(task_spec.outputs.begin(), task_spec.outputs.end(), path) == task_spec.outputs.end())
            task_spec.outputs.push_back(path);

    task_spec.source_root = source_root;
    task_spec.build_relative = build_relative;
    task_spec.command = processed.command;

    const fs::path task_command = NIXJA_TASK_PATH;
    const auto [task_store_path, _] = store->toStorePath(task_command.string());

    const auto buildPhase = make_task_command(task_spec, task_command);

    json inputSrcs = json::array({
        fs::path(store->printStorePath(task_store_path)).filename().string(),
    });

    for (const auto& input : processed.store_inputs)
        inputSrcs.push_back(input);

    for (const auto& input : inputs.store_paths)
        inputSrcs.push_back(fs::path(input).filename().string());

    /// TODO: Check if create_derivatin already does something like this
    for (const auto& input : task_spec.inputs) {
        if (!store->isInStore(input.source_store_path.string()))
            continue;

        // TODO: Check if we can skip converting to StorePath
        const auto [store_path, _] = store->toStorePath(input.source_store_path.string());

        // Every path needs to be added to input srcs
        inputSrcs.push_back(fs::path(store->printStorePath(store_path)).filename().string());
    }

    // Configure derivation.
    const DerivationSpec spec {
        .name = derivationName,
        .storeNamePrefix = "nixja-gen",
        .buildPhase = buildPhase,
        .outputMethod = "nar",
        .inputSrcs = std::move(inputSrcs),
        .extraEnv = { { "nixjaTaskArgs", make_task_arguments(task_spec) }, { "passAsFile", "nixjaTaskArgs" } },
    };

    TRY(create_derivation(edge, spec, false, store, edge_map));

    return { };
}

/// A dynamic edge is one where not all dependencies are known at build time. They
/// must be discovered.
/// A compilation edge is a subset of the dynamic edges. I'm using it to refer to the
/// edges that use have a compile command.
Result<void> process_compilation_edges(
    const std::vector<const Edge*>& edges,
    const BuildContext& ctx,
    const std::string& source_store_path,
    std::vector<Derivation>& edge_map) {

    // TODO: Inline
    const auto& store = ctx.store;
    const auto& source_root = ctx.source_root;
    const auto& build_relative = ctx.build_relative;

    /// Compilation database
    /// This is added to the store, and then passed to nixja-scan-deps as a arg.
    /// Contains a list of every compialtion command / dynamic edge.
    json database = json::array();

    std::vector<std::string> outputs;
    json store_inputs = json::array();

    // Loop through NIX_CFLAGS_COMPILE and add each src to store_inputs
    if (const char* flags = std::getenv("NIX_CFLAGS_COMPILE")) {
        for (const auto& path : parseCompileCommand(flags)) {
            if (store->isInStore(path)) {
                const auto [root, ignored] = store->toStorePath(path);
                store_inputs.push_back(std::string(root.to_string()));
            }
        }
    }

    // TODO: don't use a set
    std::set<std::pair<fs::path, fs::path>> staged_inputs;

    /// nixja always runs inside a derivation, so `source_root` is a path that
    /// also exists (and is writable) in this nested sandbox. Reconstruct the
    /// source tree at that exact path so the compilation database, scanner and
    /// tasks all agree on one absolute root.
    TaskSpec task_spec {
        .inputs = { { source_store_path, "." } },
        .source_root = source_root,
        .build_relative = ".",
        .description = "Scanning compilation dependencies",
        .exec_only = true,
    };
    store_inputs.push_back(fs::path(source_store_path).filename().string());
    for (const Edge* edge : edges) {
        if (edge->inputs_.empty() || edge->outputs_.empty())
            return Err("Compilation edge {} has no input or output", edge->id_);

        /// The nix derivation produced by the nixja-scan-deps.
        /// Since multiple derivations are produced potentially (one for each dynamic
        /// edge/compilation command)
        const std::string output_name = batch_output_name(edge);
        outputs.push_back(output_name);

        const auto processed = TRY(process_edge(edge, ctx, edge_map));

        /// Files that the ninja build edge produces when it runs
        json edge_outputs = json::array();
        for (const auto& path : processed.outputs)
            edge_outputs.push_back(path.generic_string());
        for (const auto& input : processed.store_inputs)
            store_inputs.push_back(input);

        /// List of every input node for this edge
        json ninja_inputs = json::array();
        for (const auto& path : processed.inputs)
            if (path != ".")
                ninja_inputs.push_back(path);

        for (const auto& input : processed.generated_inputs) {
            const auto& reference = input.source_store_path;
            const auto& destination = input.file_relative;
            if (destination == build_relative.lexically_normal())

                continue;

            // All scans in a batch share the same staging tree. Keep each
            // compilation's Ninja inputs, but create identical links only once.
            if (!staged_inputs.emplace(reference, destination).second)
                continue;

            task_spec.inputs.push_back(input);
        }

        database.push_back({
            { "directory", (source_root / build_relative).lexically_normal().string() },

            // Inputs passed in directly to ninja (via $in)
            { "nixja_ninja_inputs", ninja_inputs },

            { "file", ninja_inputs[0] },
            { "output", edge->outputs_.front()->path() },
            { "command", processed.command },
            { "nixja_output", output_name },
            { "nixja_outputs", edge_outputs },
            { "description", edge->GetBinding("description") },
        });
    }

    // Add the database to the nix store
    const std::string data = database.dump();
    nix::StringSource source(data);
    const auto db = store->addToStoreFromDump(source, "nixja-compile-commands.json", nix::FileSerialisationMethod::Flat, nix::ContentAddressMethod::Raw::Flat);
    const std::string db_path = store->printStorePath(db);

    spdlog::debug("Creating compilation database at {}", db_path);

    task_spec.command = fmt::format("\"{}\" -C \"{}\" \"{}\"", NIXJA_SCAN_DEPS_PATH, build_relative.string(), db_path);

    const auto build_phase = make_task_command(task_spec, NIXJA_TASK_PATH);

    /// Create the derivation that will run nixja-scan-deps, and generate a bunch of mini derivations.
    /// The output of this is a derivation with multiple output possibilities. By output possibility I mean
    /// "out".
    const DerivationSpec spec {
        .name = "compile-scan-batch",
        .storeNamePrefix = "nixja-gen",
        .buildPhase = build_phase,
        .outputMethod = "text",
        .submitOutputs = true,
        .outputs = outputs,
        .inputSrcs = std::move(store_inputs),
        .extraEnv = { { "nixjaTaskArgs", make_task_arguments(task_spec) }, { "passAsFile", "nixjaTaskArgs" } },
    };

    auto complete_spec = spec;
    complete_spec.inputSrcs.push_back(fs::path(db_path).filename().string());
    TRY(create_derivation(edges.front(), complete_spec, true, store, edge_map, edges));
    return { };
}

/// Kahns Algorithm
/// See LC Course Scheduling
/// TODO: only process target closure
Result<std::vector<const Edge*>> topo_process(
    const std::vector<const Node*>& targets,
    const State& state,
    const BuildContext& ctx,
    const std::string& source_store_path,
    std::vector<Derivation>& edge_map) {

    const auto& store = ctx.store;
    const auto& source_root = ctx.source_root;

    std::vector<fs::path> build_directories;
    std::error_code directory_error;

    fs::recursive_directory_iterator it(ctx.build_root, directory_error);
    fs::recursive_directory_iterator end;

    // This is an overly complicated loop, but its required to avoid throwing
    // Basically we are just walking through and recording each directory
    while (it != end && !directory_error) {
        if (fs::is_directory(it->symlink_status(directory_error)))
            build_directories.push_back(
                it->path().lexically_relative(source_root));

        it.increment(directory_error);
    }

    if (directory_error)
        return Err("Cannot enumerate build directories: {}", directory_error.message());

    std::sort(build_directories.begin(), build_directories.end());

    /// The number of unprocessed dependencies for a give edge
    std::vector<size_t> indegree(state.edges_.size());

    /// Adjaceny list
    /// Maps each edge to all the edges that depend on it (waiting on this edge to be processed)
    std::vector<std::vector<const Edge*>> consumers(state.edges_.size());

    /// Ready Queue
    /// A edge in this queue means that all of its dependencies have been processed
    std::queue<const Edge*> queue;

    // Obtains the entire closure for target node
    InputsCollector collector;
    for (const auto* node : targets)
        collector.VisitNode(node);

    /// Every edge that produces a node needed by target_node either directly or indirectly
    std::unordered_set<const Edge*> closure;

    // Include the target's own producing edge.
    std::unordered_set<const Edge*> target_edges;
    for (const auto* node : targets)
        if (const auto edge = node->in_edge()) {
            closure.insert(edge);
            target_edges.insert(edge);
        }

    // Add all edges that produce a dependency (direct or indirect)
    for (const auto node : collector.inputs())
        if (const Edge* edge = node->in_edge())
            closure.insert(edge);

    // TODO: Remove
    for (const Edge* edge : closure) {
        if (edge->is_phony()) {
            spdlog::debug(
                "Phony edge in closure: {} ({})",
                edge->id_,
                edge->outputs_.front()->path());
        }
    }

    // Form the adjaceny list
    for (const auto edge : closure) {
        std::unordered_set<size_t> producers;

        InputsCollector edge_inputs;
        edge_inputs.VisitNode(edge->outputs_.front());
        for (const auto node : edge_inputs.inputs()) {
            /// producer -> consumer
            /// producer outputs a node that consumer needs
            const auto producer = node->in_edge();

            // A nullptr means the node doesn't have a dependency
            if (producer && producer != edge && closure.contains(producer))
                producers.insert(producer->id_);
        }

        indegree[edge->id_] = producers.size();

        for (const auto producerId : producers)
            consumers[producerId].push_back(edge);
    }

    for (const Edge* edge : closure)
        if (indegree[edge->id_] == 0)
            // Every single edge here has no dependency edges.
            queue.push(edge);

    const auto mark_processed = [&](const Edge* edge) {
        for (const auto neighbor : consumers[edge->id_]) {
            if (--indegree[neighbor->id_] == 0)
                queue.push(neighbor);
        }
    };

    //           S1
    //          /  \
    //         v    v
    //        S2    D1 ──┐
    //         |     |   │  Batch 1
    //         v     |   │
    //        D2 ────|───┘
    //         \    /
    //          v  v
    //           D3 ─────── Batch 2
    //           |
    //           v
    //         Done
    //
    // S = Static edge
    // D = Dynamic edge

    clang::DiagnosticOptions diagnostic_options;
    auto diagnostics = clang::CompilerInstance::createDiagnostics(*llvm::vfs::getRealFileSystem(), diagnostic_options);
    size_t processed = 0;

    std::vector<const Edge*> processed_edges;
    processed_edges.reserve(closure.size());

    while (!queue.empty()) {
        std::vector<const Edge*> compilation_edges;

        // Process static edges until no more can be processed.
        // Defer dynamic edges for batch processing.
        while (!queue.empty()) {
            const auto edge = queue.front();
            queue.pop();

            // Phony dependencies only express graph ordering. Their real
            // dependencies are collected transitively by the consuming edge.
            // The requested phony target still needs an output derivation.
            if (edge->is_phony() && !target_edges.contains(edge)) {
                ++processed;
                mark_processed(edge);
                continue;
            }

            // TODO: Idk why this stuff is here. We could put it inside is_compile_command
            // TODO: We should only be calling EvaluateCommand once per command
            llvm::BumpPtrAllocator allocator;
            llvm::StringSaver saver(allocator);
            llvm::SmallVector<const char*> args;
            llvm::cl::TokenizeGNUCommandLine(edge->EvaluateCommand(), saver, args);
            diagnostics->Reset();

            // A Driver caches compilation state; do not reuse it after the
            // argument storage for the preceding edge has been destroyed.
            clang::driver::Driver compiler("clang++", llvm::sys::getDefaultTargetTriple(), *diagnostics);

            // TODO: Check if the edge has `deps = gcc`
            // TODO: Add a config to set regex matching, with a flag.
            // For example we could match deps commands with llvm-tablegen
            // and for these commands we add the -d flag, to scan it only. Then they are parsed
            // one at a time. Other commands that aren't matched trigger warnings. To
            // collect the .d file we can use the Ninja machinery.
            const bool compilation_edge = is_compile_command(compiler, args);

            // Logging only
            // TODO: Could be removed
            {
                std::vector<std::string_view> outputs;
                outputs.reserve(edge->outputs_.size());
                for (const Node* output : edge->outputs_)
                    outputs.emplace_back(output->path());

                spdlog::debug(
                    "{} edge {}: {}",
                    compilation_edge ? "Deferring dynamic" : "Processing static",
                    edge->id_,
                    fmt::join(outputs, ", "));
            }

            // Defer processing of dynamic edges
            if (compilation_edge) {
                compilation_edges.push_back(edge);
                continue;
            }

            TRY(process_static_edge(
                edge,
                ctx,
                source_store_path,
                build_directories,
                edge_map));

            processed_edges.push_back(edge);

            processed++;
            mark_processed(edge);
        }

        if (compilation_edges.empty())
            break;

        // Process every currently available dynamic edge as a batch.
        TRY(process_compilation_edges(
            compilation_edges,
            ctx,
            source_store_path,
            edge_map));

        processed += compilation_edges.size();

        // Release consumers only after the entire batch is processed.
        for (const auto edge : compilation_edges) {
            processed_edges.push_back(edge);
            mark_processed(edge);
        }
    }

    if (processed != closure.size())
        return Err("Could not process all Ninja edges: dependency cycle or unsupported graph");

    return processed_edges;
}

Result<std::string> nixja_gen(const BuildContext& ctx) {
    const auto& store = ctx.store;
    const auto& requested_targets = ctx.targets;
    const auto& source_root = ctx.source_root;
    const auto& build_root = ctx.build_root;
    const auto& ninja_file = ctx.ninja_file;

    spdlog::debug("[nixja-gen] Generating derivations for {} requested targets", requested_targets.size());

    // Change CWD to `build_dir` because if the `ninja_file` has any relative includes
    // then it will look relative to the `build_dir`
    TRY_EC(fs::current_path(build_root));

    State state;
    RealDiskInterface disk;
    ManifestParser parser(&state, &disk);

    std::string error;

    if (!parser.Load(ninja_file.string(), &error))
        return Err(error);

    /// The targets to build
    // TODO: Think about how I want to pass this, since I'm building only inside of a derivation I have more
    // flexibility
    std::vector<const Node*> targets;
    if (requested_targets.empty()) {
        const auto defaults = state.DefaultNodes(&error);
        if (!error.empty())
            return Err(error);
        if (defaults.empty())
            return Err("Ninja manifest has no default targets");
        targets.assign(defaults.begin(), defaults.end());
    } else {
        for (const auto& name : requested_targets) {
            const Node* node = state.LookupNode(name);
            if (!node)
                return Err("Unknown Ninja target '{}'", name);
            if (std::find(targets.begin(), targets.end(), node) == targets.end())
                targets.push_back(node);
        }
    }

    spdlog::debug("Loaded Ninja manifest with {} edges", state.edges_.size());

    TRY_EC(fs::current_path(source_root));

    const auto stored = store->addToStore(
        nixja_store_name(source_root.filename().string(), "nixja-gen"),
        nix::makeFSSourceAccessor(source_root),
        nix::ContentAddressMethod::Raw::NixArchive,
        nix::HashAlgorithm::SHA256);

    const std::string source_store_path = store->printStorePath(stored);

    std::vector<Derivation> edge_map(state.edges_.size());

    const auto processed_edges = TRY(topo_process(
        targets,
        state,
        ctx,
        source_store_path,
        edge_map));

    json finalInputDrvs = json::object();

    std::string install = fmt::format(
        "mkdir -p \"$out\"\n"
        "cp -a --no-preserve=ownership \"{}/.\" \"$out/\"\n"
        "chmod -R u+w \"$out\"\n",
        source_store_path);

    for (const Edge* edge : processed_edges) {

        // TODO: Do I Need to check that edge is not null?

        if (edge->is_phony())
            continue;

        const Derivation& derivation = edge_map[edge->id_];

        if (derivation.derivation_store_path.empty())
            return Err("No derivation generated for edge {}", edge->id_);

        // For a dynamic target, `target_derivation.derivation_store_path` is a *.drv.drv.
        // We need to unwrap it to obtain the .drv which we then return
        // and pass to nix-build to turn that .drv into a output

        /// This derivation depends on a *.drv.drv file
        auto& input = finalInputDrvs[derivation.derivation_path];

        if (input.is_null())
            input = { { "dynamicOutputs", json::object() }, { "outputs", json::array() } };

        // Checks whther `output_name` is missing from input["outputs"]
        if (std::find(input["outputs"].begin(), input["outputs"].end(), derivation.output_name) == input["outputs"].end())
            input["outputs"].push_back(derivation.output_name);

        if (derivation.generates_drv)
            input["dynamicOutputs"][derivation.output_name] = {
                { "dynamicOutputs", json::object() }, { "outputs", json::array({ "out" }) }
            };

        install += fmt::format(
            "cp -a --no-preserve=ownership --remove-destination "
            "\"{}/.\" \"$out/\"\n"
            "chmod -R u+w \"$out\"\n",
            derivation.output_path);
    }

    // A builder RPC output must have the parent derivation's output name.
    const auto* name = std::getenv("name");
    if (!name || !std::string_view(name).ends_with(".drv"))
        return Err("The enclosing derivation's name must end in .drv");
    std::string final_name(name);
    final_name.resize(final_name.size() - 4);

    /// The final derivation (*.drv)
    const auto final_drv = TRY(writeDerivation(store, {
                                                          .name = final_name,
                                                          .storeNamePrefix = "",
                                                          .buildPhase = "",
                                                          .installPhase = install,
                                                          .outputMethod = "nar",
                                                          .inputSrcs = {
                                                              std::string(stored.to_string()),
                                                          },
                                                          .inputDrvs = finalInputDrvs,
                                                      }));

    spdlog::debug("Generated derivation: {}", store->printStorePath(final_drv));

    return store->printStorePath(final_drv);
}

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
