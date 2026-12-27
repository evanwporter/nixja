{ inputs, ... }:
let
    internalOverlay =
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
        final: prev: {
            nix = prev.nixVersions.nix_2_36;

            libninja = import ./pkgs/libninja.nix {
                pkgs = final;
                ninja = prev.ninja;
            };
            libpatchelf = import ./pkgs/libpatchelf.nix {
                pkgs = final;
                patchelf = prev.patchelf;
            };
            # mkMesonPackage = final.callPackage ./pkgs/mkMesonPackage { };
            mkMesonDerivation = final.callPackage ./pkgs/mkMesonDerivation { };
            mkCMakeDerivation = final.callPackage ./pkgs/mkCMakeDerivation { };
            mkNinjaDerivation = final.callPackage ./pkgs/mkNinjaDerivation { };
            # mkKatiDerivation = final.callPackage ./pkgs/mkKatiDerivation { };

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

in
{
    flake.overlays.default =
        final: prev:
        let
            internal = prev.extend internalOverlay;
        in
        {
            inherit (internal)
                nixja
                mkMesonDerivation
                ;
        };

    perSystem = { system, ... }: {
        _module.args.pkgs = import inputs.nixpkgs {
            inherit system;
            overlays = [ internalOverlay ];
        };
    };
}
