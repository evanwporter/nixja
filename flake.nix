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
                "aarch64-linux"
                "aarch64-darwin"
                "x86_64-darwin"
            ];

            pkgsFor =
                system:
                import nixpkgs {
                    inherit system;
                    overlays = [ self.overlays.default ];
                };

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
            overlays.default = final: prev: {
                nix = prev.nixVersions.nix_2_36;
                libninja = import ./nix/libninja.nix {
                    pkgs = final;
                    ninja = prev.ninja;
                };
                libpatchelf = import ./nix/libpatchelf.nix {
                    pkgs = final;
                    patchelf = prev.patchelf;
                };
                corePackages = with final; [
                    bash
                    coreutils
                    findutils
                    which
                    patchelf
                    stdenv.cc
                    clang-tools
                ];

                corePath = final.lib.makeBinPath (final.corePackages ++ [ final.llvmPackages_22.clang ]);

                # Builder for a single scanned Ninja edge.
                nixja-task = import ./nix/nixja-task.nix {
                    pkgs = final;
                    inherit self tree-sitter-bash;
                };

                # C++ dependency scanner
                nixja-scan-deps = import ./nix/nixja-scan-deps.nix {
                    pkgs = final;
                    inherit self tree-sitter-bash;
                };

                # C++ driver
                nixja = import ./nix/nixja.nix {
                    pkgs = final;
                    inherit self tree-sitter-bash;
                };
            };

            pkgs = pkgsFor;

            packages = forAllSystems (pkgs: {
                default = pkgs.nixja;
                nixja = pkgs.nixja;
                nixja-scan-deps = pkgs.nixja-scan-deps;
                nixja-task = pkgs.nixja-task;
                libninja = pkgs.libninja;
                libpatchelf = pkgs.libpatchelf;
            });

            apps = forAllSystems (pkgs: {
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
            });

            checks = forAllSystems (
                pkgs:
                builtins.mapAttrs (_: fixture: import ./tests/nested-build.nix ({ inherit pkgs; } // fixture)) {
                    nested-hello = {
                        fixture = "hello";
                        target = "hello";
                        expected = "Hello dynamic derivations!";
                    };
                    nested-header = {
                        fixture = "header";
                        target = "hello";
                        expected = "Hello header example!";
                    };
                    nested-generated-header = {
                        fixture = "generated-header";
                        target = "main";
                        expected = "Hello generated header example!";
                    };
                    nested-multi-source = {
                        fixture = "multi-source";
                        target = "main";
                        expected = "Hello multi-source example!";
                    };
                }
            );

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
