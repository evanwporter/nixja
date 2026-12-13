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
            outputsFor = pkgs: import ./nix/flake/packages.nix { inherit pkgs tree-sitter-bash nixja-upstream; };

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

            packages = forAllSystems (pkgs: (outputsFor pkgs).packages);

            legacyPackages = forAllSystems (
                pkgs:
                (outputsFor pkgs).legacyPackages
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

            devShells = forAllSystems (pkgs: (outputsFor pkgs).devShells);
        };
}
