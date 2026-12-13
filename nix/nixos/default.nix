{ self, pkgs }:
let
    lib = pkgs.lib;
    tests = {
        nix-build-hello = import ./tests/nix-build-hello.nix;
        nix-build-header = import ./tests/nix-build-header.nix;
        nix-build-multi-source = import ./tests/nix-build-multi-source.nix;
        nix-build-shared-lib = import ./tests/nix-build-shared-lib.nix;
        nix-build-run-script = import ./tests/nix-build-run-script.nix;
        nix-build-dynamic-deps = import ./tests/nix-build-dynamic-deps.nix;
    };
    rigs = lib.mapAttrs (
        name: module:
        (self.inputs.nixpkgs.lib.nixos.evalTest {
            imports = [
                {
                    inherit name;
                    _module.args = { inherit self; };
                }
                module
            ];
            hostPkgs = pkgs;
            node = { inherit pkgs; };
        }).config.result
    ) tests;
in
{
    checks = lib.mapAttrs' (name: rig: lib.nameValuePair "nixos-test-${name}" rig.test) rigs;
    legacyPackages = lib.mapAttrs' (name: rig: lib.nameValuePair "driver-${name}" rig.driver) rigs;
    apps = lib.mapAttrs' (
        name: rig:
        lib.nameValuePair "test-${name}" {
            type = "app";
            program = "${rig.driver}/bin/nixos-test-driver";
        }
    ) rigs;
}
