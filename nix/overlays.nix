{ self, inputs, ... }:
{
    flake.overlays.internal =
        let
            fileset = inputs.nixpkgs.lib.fileset;
            componentSrc =
                component: extra:
                fileset.toSource {
                    root = ../.;
                    fileset = fileset.unions (
                        [
                            ../src/common
                            component
                            ../CMakeLists.txt
                            ../VERSION
                        ]
                        ++ extra
                    );
                };
        in
        final: prev:
        (import ./pkgs/tests { inherit self final; })
        // {
            nix = prev.nixVersions.nix_2_36;
            tree-sitter-bash = import ./pkgs/tree-sitter-bash.nix { pkgs = final; };

            libninja = import ./pkgs/libninja.nix {
                pkgs = final;
                ninja = prev.ninja;
            };
            libpatchelf = import ./pkgs/libpatchelf.nix {
                pkgs = final;
                patchelf = prev.patchelf;
            };
            mkMesonPackage = final.callPackage ./pkgs/mkMesonPackage { };
            mkCMakePackage = final.callPackage ./pkgs/mkCMakePackage { };
            mkNinjaPackage = final.callPackage ./pkgs/mkNinjaPackage { };
            mkKatiDerivation = final.callPackage ./pkgs/mkKatiDerivation { };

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
            nixja-task = import ./pkgs/nixja-task.nix {
                pkgs = final;
                nixja-src = componentSrc ../src/nixja-task [ ../external/expected_fs.hpp ];
            };

            # C++ dependency scanner
            nixja-scan-deps = import ./pkgs/nixja-scan-deps.nix {
                pkgs = final;
                nixja-src = componentSrc ../src/nixja-scan-deps [ ../external/clang-scan-deps ];
            };

            # C++ driver
            nixja = import ./pkgs/nixja.nix {
                pkgs = final;
                nixja-src = componentSrc ../src/nixja [ ../external/expected_fs.hpp ];
            };
        };

    perSystem = { system, ... }: {
        _module.args.pkgs = import inputs.nixpkgs {
            inherit system;
            overlays = [ self.overlays.internal ];
        };
    };
}
