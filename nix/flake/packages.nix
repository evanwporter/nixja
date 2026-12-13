{ self, lib, ... }:
{
    perSystem = { pkgs, system, ... }: {
        packages = {
            inherit (pkgs)
                nixja
                nixja-task
                nixja-scan-deps
                ;

            default = pkgs.buildEnv {
                name = "nix-ninja";
                paths = with pkgs; [
                    nixja
                    nixja-scan-deps
                    nixja-task
                ];
            };
        };

        # The examples are dynamic derivations, which can only be instantiated
        # when the `dynamic-derivations` experimental feature is enabled (probed
        # via the feature-gated `builtins.outputOf`).
        legacyPackages = lib.optionalAttrs (builtins ? outputOf) {
            example-hello = pkgs.example-hello.target;
            example-header = pkgs.example-header.target;
            example-multi-source = pkgs.example-multi-source.target;
            example-shared-lib = pkgs.example-shared-lib.target;
            example-run-script = pkgs.example-run-script.target;
            example-dynamic-deps = pkgs.example-dynamic-deps.target;
            example-nix = pkgs.example-nix.target;
        };

        devShells.default =
            let
                llvmPkgs = pkgs.llvmPackages_22;
            in
            (pkgs.mkShell.override {
                stdenv = llvmPkgs.stdenv;
            })
                {
                    packages =
                        pkgs.corePackages
                        ++ (with pkgs; [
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
                            (tree-sitter-bash pkgs)
                            muon

                            # Nix
                            nix
                            boost

                            # Utilities
                            bear
                            gnumake
                            jq

                            # Python
                            uv
                            python313
                            python3Packages.pytest

                            vhs
                            nixja-upstream.packages.${system}.default

                            (writeShellScriptBin "nds" ''
                                exec ${nix}/bin/nix derivation show "$@"
                            '')
                        ])
                        ++ (with llvmPkgs; [
                            llvm
                            clang
                            clang-tools
                        ]);

                    shellHook = ''
                        export Clang_DIR="${llvmPkgs.clang-unwrapped.dev}/lib/cmake/clang"
                        export UV_PYTHON_DOWNLOADS=never
                        export UV_PYTHON="${pkgs.python313}/bin/python3"
                    '';
                };
    };
}
