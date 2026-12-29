{
    description = "A simple incremental build demo using nixja";

    inputs = {
        nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
        nixja.url = "github:evanwporter/nixja";
        nixja.inputs.nixpkgs.follows = "nixpkgs";
    };

    outputs =
        { nixpkgs, nixja, ... }:
        let
            system = "x86_64-linux";
            pkgs = import nixpkgs {
                inherit system;
                overlays = [ nixja.overlays.default ];
            };
        in
        {
            packages.${system}.default = pkgs.callPackage ./default.nix { };
            devShells.${system}.default = pkgs.mkShell {
                packages = [
                    pkgs.nixja
                    pkgs.meson
                    pkgs.ninja
                    pkgs.vhs
                ];
                shellHook = ''
                    set -g fish_autosuggestion_enabled 0
                '';
            };
        };
}
