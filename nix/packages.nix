{
    inputs,
    ...
}:
{
    perSystem = { pkgs, system, ... }: {
        packages = {
            default = pkgs.nixja;
            inherit (pkgs)
                nixja
                nixja-scan-deps
                nixja-task
                libninja
                libpatchelf
                ;
        };

        apps = {
            default = { type = "app"; program = "${pkgs.nixja}/bin/nixja"; };
            nixja = { type = "app"; program = "${pkgs.nixja}/bin/nixja"; };
            nixja-scan-deps = { type = "app"; program = "${pkgs.nixja-scan-deps}/bin/nixja-scan-deps"; };
            nixja-task = { type = "app"; program = "${pkgs.nixja-task}/bin/nixja-task"; };
        };

        # The examples are dynamic derivations, which can only be instantiated
        # when the `dynamic-derivations` experimental feature is enabled (probed
        # via the feature-gated `builtins.outputOf`).
        legacyPackages = pkgs.lib.optionalAttrs (builtins ? outputOf) {
            example-hello = pkgs.example-hello.target;
            example-header = pkgs.example-header.target;
            example-multi-source = pkgs.example-multi-source.target;
            example-shared-lib = pkgs.example-shared-lib.target;
            example-run-script = pkgs.example-run-script.target;
            example-dynamic-deps = pkgs.example-dynamic-deps.target;
            example-generated-header = pkgs.example-generated-header.target;
            example-generated-tool = pkgs.example-generated-tool.target;
            example-fmt-lib = pkgs.example-fmt-lib.target;
            example-fmt-pch = pkgs.example-fmt-pch.target;
            example-phony = pkgs.example-phony.target;
        };

        devShells =
            let
                llvmPkgs = pkgs.llvmPackages_22;
            in
            {
                default =
                    (pkgs.mkShell.override {
                        stdenv = llvmPkgs.stdenv;
                    })
                        {
                            packages =
                                pkgs.corePackages
                                ++ (
                                    with pkgs;
                                    [
                                        # C++ development
                                        cmake
                                        meson
                                        ninja
                                        nlohmann_json
                                        pkg-config
                                        fmt
                                        argparse
                                        libninja
                                        libpatchelf
                                        spdlog
                                        gtest
                                        tree-sitter
                                        tree-sitter-bash
                                        muon

                                        # Nix
                                        nix
                                        boost # https://github.com/NixOS/nix/issues/13782

                                        # Utilities
                                        bear
                                        gnumake
                                        jq

                                        # Python
                                        uv
                                        python313
                                        python3Packages.pytest

                                        vhs
                                        inputs.nixja-upstream.packages.${pkgs.stdenv.hostPlatform.system}.default

                                        (writeShellScriptBin "nds" ''
                                            exec ${nix}/bin/nix derivation show "$@"
                                        '')
                                    ]
                                    ++ (with llvmPkgs; [
                                        llvm
                                        clang
                                        clang-tools
                                    ])
                                );

                            shellHook = ''
                                export Clang_DIR="${llvmPkgs.clang-unwrapped.dev}/lib/cmake/clang"
                                export UV_PYTHON_DOWNLOADS=never
                                export UV_PYTHON="${pkgs.python313}/bin/python3"
                            '';
                        };
            };
    };
}
