{
    inputs,
    ...
}:
{
    perSystem = { pkgs, system, ... }: {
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
