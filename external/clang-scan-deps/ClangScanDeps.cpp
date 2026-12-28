//===- ClangScanDeps.cpp - Implementation of clang-scan-deps --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ClangScanDeps.hpp"

#include "clang/DependencyScanning/DependencyScanningService.h"
#include "clang/DependencyScanning/DependencyScanningWorker.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/DependencyScanningTool.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/FileUtilities.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/Signals.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/ThreadPool.h"
#include "llvm/Support/Threading.h"
#include "llvm/Support/Timer.h"
#include "llvm/Support/VirtualFileSystem.h"
#include "llvm/TargetParser/Host.h"
#include <memory>
#include <mutex>
#include <optional>

using namespace clang;
using namespace tooling;
using namespace dependencies;

namespace {

    class NixjaDependencyConsumer : public DependencyConsumer {
    public:
        std::vector<std::string> Dependencies;

        void handleFileDependency(StringRef File) override {
            Dependencies.emplace_back(File.str());
        }

        void handleDependencyOutputOpts(
            const DependencyOutputOptions&) override { }

        void handlePrebuiltModuleDependency(
            PrebuiltModuleDep) override { }

        void handleModuleDependency(ModuleDeps) override { }

        void handleDirectModuleDependency(ModuleID) override { }

        void handleVisibleModule(std::string) override { }

        void handleContextHash(std::string) override { }
    };

    enum ResourceDirRecipeKind {
        RDRK_ModifyCompilerPath,
        RDRK_InvokeCompiler,
    };

    static std::string OutputFileName = "-";
    static ScanningMode ScanMode = ScanningMode::DependencyDirectivesScan;
    static ScanningOutputFormat Format = ScanningOutputFormat::Make;
    static ScanningOptimizations OptimizeArgs;
    static std::string ModuleFilesDir;
    static bool EagerLoadModules;
    static unsigned NumThreads = 0;
    static std::string CompilationDB;
    static std::optional<std::string> ModuleNames;
    static std::vector<std::string> ModuleDepTargets;
    static std::string TranslationUnitFile;
    static bool DeprecatedDriverCommand;
    static ResourceDirRecipeKind ResourceDirRecipe;
    static bool Verbose;
    static bool PrintTiming;
    static bool EmitVisibleModules;
    static llvm::BumpPtrAllocator Alloc;
    static llvm::StringSaver Saver { Alloc };
    static std::vector<const char*> CommandLine;

#ifndef NDEBUG
    static constexpr bool DoRoundTripDefault = true;
#else
    static constexpr bool DoRoundTripDefault = false;
#endif

    static bool RoundTripArgs = DoRoundTripDefault;
    static bool VerbatimArgs = false;

    class SharedStream {
    public:
        SharedStream(raw_ostream& OS) : OS(OS) { }
        void applyLocked(llvm::function_ref<void(raw_ostream& OS)> Fn) {
            std::unique_lock<std::mutex> LockGuard(Lock);
            Fn(OS);
            OS.flush();
        }

    private:
        std::mutex Lock;
        raw_ostream& OS;
    };

    class ResourceDirectoryCache {
    public:
        /// findResourceDir finds the resource directory relative to the clang
        /// compiler being used in Args, by running it with "-print-resource-dir"
        /// option and cache the results for reuse. \returns resource directory path
        /// associated with the given invocation command or empty string if the
        /// compiler path is NOT an absolute path.
        StringRef findResourceDir(const tooling::CommandLineArguments& Args, bool ClangCLMode) {
            if (Args.size() < 1)
                return "";

            const std::string& ClangBinaryPath = Args[0];
            if (!llvm::sys::path::is_absolute(ClangBinaryPath))
                return "";

            const std::string& ClangBinaryName = std::string(llvm::sys::path::filename(ClangBinaryPath));

            std::unique_lock<std::mutex> LockGuard(CacheLock);
            const auto& CachedResourceDir = Cache.find(ClangBinaryPath);
            if (CachedResourceDir != Cache.end())
                return CachedResourceDir->second;

            const std::array<StringRef, 2> PrintResourceDirArgs {
                ClangBinaryName,
                ClangCLMode ? "/clang:-print-resource-dir" : "-print-resource-dir"
            };

            llvm::SmallString<64> OutputFile, ErrorFile;
            llvm::sys::fs::createTemporaryFile("print-resource-dir-output", "" /*no-suffix*/, OutputFile);
            llvm::sys::fs::createTemporaryFile("print-resource-dir-error", "" /*no-suffix*/, ErrorFile);
            llvm::FileRemover OutputRemover(OutputFile.c_str());
            llvm::FileRemover ErrorRemover(ErrorFile.c_str());
            std::optional<StringRef> Redirects[] = {
                { "" }, // Stdin
                OutputFile.str(),
                ErrorFile.str(),
            };
            if (llvm::sys::ExecuteAndWait(ClangBinaryPath, PrintResourceDirArgs, { }, Redirects)) {
                auto ErrorBuf = llvm::MemoryBuffer::getFile(ErrorFile.c_str(), /*IsText=*/true);
                llvm::errs() << ErrorBuf.get()->getBuffer();
                return "";
            }

            auto OutputBuf = llvm::MemoryBuffer::getFile(OutputFile.c_str(), /*IsText=*/true);
            if (!OutputBuf)
                return "";
            StringRef Output = OutputBuf.get()->getBuffer().rtrim('\n');

            return Cache[ClangBinaryPath] = Output.str();
        }

    private:
        std::map<std::string, std::string> Cache;
        std::mutex CacheLock;
    };

} // end anonymous namespace

/// Prints any diagnostics produced during a dependency scan.
static void handleDiagnostics(StringRef Input, StringRef Diagnostics, SharedStream& Errs) {
    if (Diagnostics.empty())
        return;

    Errs.applyLocked([&](raw_ostream& OS) {
        OS << "Diagnostics while scanning dependencies for '" << Input << "':\n";
        OS << Diagnostics;
    });
}

std::vector<ScanResult> clang_scan_deps(
    std::unique_ptr<tooling::CompilationDatabase> Compilations,
    const ScanOptions& options) {

    llvm::InitializeAllTargetInfos();

    if (!Compilations)
        throw std::runtime_error("Missing compilation database");

    if (!options.verbatim_args) {
        Compilations = expandResponseFiles(
            std::move(Compilations),
            llvm::vfs::getRealFileSystem());

        Compilations = inferTargetAndDriverMode(
            std::move(Compilations));

        Compilations = inferToolLocation(
            std::move(Compilations));
    }

    auto AdjustingCompilations = std::make_unique<tooling::ArgumentsAdjustingCompilations>(
        std::move(Compilations));

    ResourceDirectoryCache ResourceDirCache;

    const char* cc_type = std::getenv("NIXJA_CC_TYPE");
    const char* cc_version = std::getenv("NIXJA_CC_VERSION");

    auto ArgsAdjuster =
        [&ResourceDirCache, &options, &cc_type, &cc_version](
            const tooling::CommandLineArguments& Args,
            StringRef FileName) {
            std::string LastO;
            bool HasResourceDir = false;
            bool ClangCLMode = false;

            auto FlagsEnd = llvm::find(Args, "--");

            if (FlagsEnd != Args.begin()) {
                ClangCLMode = llvm::sys::path::stem(Args[0])
                                  .contains_insensitive("clang-cl")
                    || llvm::is_contained(
                                  Args, "--driver-mode=cl");

                auto R = std::make_reverse_iterator(FlagsEnd);
                auto E = Args.rend();

                if (E != R)
                    E--;

                for (auto I = R; I != E; ++I) {
                    StringRef Arg = *I;

                    if (ClangCLMode) {
                        if ((I + 1) != E && I[1] == "-Xclang")
                            continue;

                        if (LastO.empty()) {
                            if ((Arg == "-o" || Arg == "/o") && I != R)
                                LastO = I[-1];
                            else if (Arg.starts_with("/Fo") || Arg.starts_with("-Fo"))
                                LastO = Arg.drop_front(3).str();
                            else if (Arg.starts_with("/o") || Arg.starts_with("-o"))
                                LastO = Arg.drop_front(2).str();

                            if (!LastO.empty() && !llvm::sys::path::has_extension(LastO))
                                LastO.append(".obj");
                        }
                    }

                    if (Arg == "-resource-dir")
                        HasResourceDir = true;
                }
            }

            tooling::CommandLineArguments AdjustedArgs(
                Args.begin(), FlagsEnd);

            if (cc_type && cc_version && std::string_view(cc_type) == "gcc") {
                AdjustedArgs.emplace_back(
                    std::string("-fgnuc-version=") + cc_version);

                AdjustedArgs.emplace_back("-U__clang__");
                AdjustedArgs.emplace_back("-U__clang_major__");
                AdjustedArgs.emplace_back("-U__clang_minor__");
                AdjustedArgs.emplace_back("-U__clang_patchlevel__");
                AdjustedArgs.emplace_back("-U__clang_version__");
            }

            if (ClangCLMode && !LastO.empty()) {
                AdjustedArgs.push_back("/clang:-o");
                AdjustedArgs.push_back("/clang:" + LastO);
            }

            if (std::string_view(cc_type) != "gcc" && !HasResourceDir && options.invoke_compiler_for_resource_dir) {

                StringRef ResourceDir = ResourceDirCache.findResourceDir(
                    Args, ClangCLMode);

                if (!ResourceDir.empty()) {
                    AdjustedArgs.push_back("-resource-dir");
                    AdjustedArgs.push_back(
                        std::string(ResourceDir));
                }
            }

            AdjustedArgs.insert(
                AdjustedArgs.end(), FlagsEnd, Args.end());

            return AdjustedArgs;
        };

    if (!options.verbatim_args)
        AdjustingCompilations->appendArgumentsAdjuster(
            ArgsAdjuster);

    SharedStream Errs(llvm::errs());

    const auto Inputs = AdjustingCompilations->getAllCompileCommands();

    std::vector<ScanResult> Results(Inputs.size());

    if (Inputs.empty())
        return Results;

    std::atomic<bool> HadErrors(false);
    std::atomic<size_t> Index(0);

    auto ScanningTask = [&](DependencyScanningService& Service) {
        DependencyScanningWorker Worker(
            Service,
            llvm::vfs::createPhysicalFileSystem());

        while (true) {
            const size_t LocalIndex = Index.fetch_add(1);

            if (LocalIndex >= Inputs.size())
                break;

            const auto& Input = Inputs[LocalIndex];

            std::string S;
            llvm::raw_string_ostream OS(S);

            DiagnosticOptions DiagOpts;
            DiagOpts.ShowCarets = false;

            TextDiagnosticPrinter DiagConsumer(OS, DiagOpts);

            NixjaDependencyConsumer Consumer;
            CallbackActionController Controller(nullptr);

            const bool Success = tooling::computeDependencies(
                Worker,
                Input.Directory,
                Input.CommandLine,
                Consumer,
                Controller,
                DiagConsumer);

            handleDiagnostics(Input.Filename, S, Errs);

            if (!Success) {
                HadErrors = true;
                continue;
            }

            Results[LocalIndex] = {
                Input.Filename,
                Input.Output,
                std::move(Consumer.Dependencies)
            };
        }
    };

    DependencyScanningService Service(
        options.mode,
        ScanningOutputFormat::Make,
        options.optimizations,
        options.eager_load_modules,
        /*TraceVFS=*/false);

    llvm::Timer T;
    T.startTimer();

    if (Inputs.size() == 1) {
        ScanningTask(Service);
    } else {
        llvm::DefaultThreadPool Pool(
            llvm::hardware_concurrency(options.num_threads));

        if (options.verbose) {
            llvm::errs()
                << "Running clang-scan-deps on "
                << Inputs.size()
                << " files using "
                << Pool.getMaxConcurrency()
                << " workers\n";
        }

        for (unsigned I = 0;
             I < Pool.getMaxConcurrency();
             ++I) {
            Pool.async([&]() {
                ScanningTask(Service);
            });
        }

        Pool.wait();
    }

    T.stopTimer();

    if (options.print_timing) {
        llvm::errs()
            << "wall time [s]\t"
            << "process time [s]\t"
            << "instruction count\n";

        const llvm::TimeRecord& R = T.getTotalTime();

        llvm::errs()
            << llvm::format("%0.4f", R.getWallTime()) << "\t"
            << llvm::format("%0.4f", R.getProcessTime()) << "\t"
            << llvm::format("%llu", R.getInstructionsExecuted())
            << "\n";
    }

    if (HadErrors)
        throw std::runtime_error("Dependency scanning failed");

    return Results;
}
