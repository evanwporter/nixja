{ self, inputs, ... }:
let
    pkgsFor =
        system:
        import inputs.nixpkgs {
            inherit system;
            overlays = [ self.overlays.default ];
        };
in
{
    imports = [
        ./packages.nix
        ./devshell.nix
    ];
    flake.overlays.default = import ./overlays.nix { inherit self; };
    flake.pkgs = pkgsFor;
    perSystem = { system, ... }: {
        _module.args.pkgs = pkgsFor system;
    };
}
