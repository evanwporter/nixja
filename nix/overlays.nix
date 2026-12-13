{ self, inputs, ... }:
{
    flake.overlays.internal =
        let
            nixja-src = inputs.nixpkgs.lib.fileset.toSource {
                root = ../.;
                fileset = inputs.nixpkgs.lib.fileset.unions [
                    ../src
                    ../CMakeLists.txt
                    ../VERSION
                    ../cmake/toolchain.cmake
                    ../external/expected_fs.hpp
                    ../external/clang-scan-deps
                ];
            };
        in
        final: prev: {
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

        example-hello = final.mkMesonPackage {
            name = "example-hello";
            src = self.outPath + "/tests/data/hello";
            target = "main";
        };

        example-header = final.mkMesonPackage {
            name = "example-header";
            src = self.outPath + "/tests/data/header";
            target = "main";
            nativeBuildInputs = [ final.pkg-config ];
            buildInputs = [ final.nlohmann_json ];
        };

        example-multi-source = final.mkMesonPackage {
            name = "example-multi-source";
            src = self.outPath + "/tests/data/multi-source";
            target = "main";
        };

        example-shared-lib = final.mkMesonPackage {
            name = "example-shared-lib";
            src = self.outPath + "/tests/data/shared-lib";
            target = "main";
        };

        example-run-script = final.mkMesonPackage {
            name = "example-run-script";
            src = self.outPath + "/tests/data/run-script";
            target = "main";
        };

        example-dynamic-deps = final.mkMesonPackage {
            name = "example-dynamic-deps";
            src = self.outPath + "/tests/data/dynamic-deps";
            target = "main";
            nativeBuildInputs = [ final.pkg-config ];
            buildInputs = [ final.nlohmann_json ];
        };

        example-generated-header = final.mkMesonPackage {
            name = "example-generated-header";
            src = self.outPath + "/tests/data/generated-header";
            target = "main";
        };

        example-generated-tool = final.mkCMakePackage {
            name = "example-generated-tool";
            src = self.outPath + "/tests/data/generated-tool";
            target = "main";
        };

        example-fmt-lib = final.mkMesonPackage {
            name = "example-fmt-lib";
            src = self.outPath + "/tests/data/fmt-lib";
            target = "main";
            nativeBuildInputs = [ final.pkg-config ];
            buildInputs = [ final.fmt ];
        };

        example-fmt-pch = final.mkCMakePackage {
            name = "example-fmt-pch";
            src = self.outPath + "/tests/data/fmt-pch";
            target = "main";
            buildInputs = [ final.fmt ];
        };

        example-phony = final.mkNinjaPackage {
            name = "example-phony";
            src = self.outPath + "/tests/data/phony";
            target = "all";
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
        nixja-task = import ./pkgs/nixja-task.nix {
            pkgs = final;
            inherit nixja-src;
        };

        # C++ dependency scanner
        nixja-scan-deps = import ./pkgs/nixja-scan-deps.nix {
            pkgs = final;
            inherit nixja-src;
        };

        # C++ driver
        nixja = import ./pkgs/nixja.nix {
            pkgs = final;
            inherit nixja-src;
        };
    };

    perSystem = { system, ... }: {
        _module.args.pkgs = import inputs.nixpkgs {
            inherit system;
            overlays = [ self.overlays.internal ];
        };
    };
}
