{
    description = "Nixja C++ development environment";

    inputs = {
        nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
        nixja-upstream.url = "github:evanwporter/nixja";
    };

    outputs =
        {
            self,
            nixpkgs,
            nixja-upstream,
        }:
        let
            systems = [
                "x86_64-linux"
                # "aarch64-linux"
                # "aarch64-darwin"
            ];

            pkgsFor =
                system:
                import nixpkgs {
                    inherit system;
                    overlays = [ self.overlays.default ];
                };

            nixosTestsFor = pkgs: import ./nix/nixos { inherit self pkgs; };

            forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f (pkgsFor system));

            tree-sitter-bash =
                pkgs:
                pkgs.stdenv.mkDerivation {
                    inherit (pkgs.tree-sitter.grammars.tree-sitter-bash)
                        version
                        src
                        ;

                    pname = "tree-sitter-bash";

                    makeFlags = [
                        "PREFIX=$(out)"
                    ];
                };
        in
        {
            overlays.default = import ./nix/flake/overlays.nix { inherit self tree-sitter-bash; };

            pkgs = pkgsFor;

            packages = forAllSystems (pkgs: {
                default = pkgs.nixja;
                nixja = pkgs.nixja;
                nixja-scan-deps = pkgs.nixja-scan-deps;
                nixja-task = pkgs.nixja-task;
                libninja = pkgs.libninja;
                libpatchelf = pkgs.libpatchelf;
            });

            legacyPackages = forAllSystems (
                pkgs:
                nixpkgs.lib.optionalAttrs (builtins ? outputOf) {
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
                }
                // (nixosTestsFor pkgs).legacyPackages
            );

            apps = forAllSystems (
                pkgs:
                (nixosTestsFor pkgs).apps
                // {
                    default = {
                        type = "app";
                        program = "${pkgs.nixja}/bin/nixja";
                    };

                    nixja = {
                        type = "app";
                        program = "${pkgs.nixja}/bin/nixja";
                    };

                    nixja-scan-deps = {
                        type = "app";
                        program = "${pkgs.nixja-scan-deps}/bin/nixja-scan-deps";
                    };

                    nixja-task = {
                        type = "app";
                        program = "${pkgs.nixja-task}/bin/nixja-task";
                    };
                }
            );

            checks = forAllSystems (pkgs: (nixosTestsFor pkgs).checks);

            devShells = forAllSystems (
                pkgs:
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
                                            (tree-sitter-bash pkgs)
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
                                            nixja-upstream.packages.${pkgs.stdenv.hostPlatform.system}.default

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
                }
            );
        };
}
