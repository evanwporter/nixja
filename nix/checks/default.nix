{ ... }:
{
    perSystem =
        { pkgs, ... }:
        {
            checks = {
                nixja = import ./nixja.nix pkgs;
                noctalia = import ./noctalia.nix pkgs;
                # clang = import ./clang.nix pkgs;
                ninja = import ./ninja.nix pkgs;
                nix = import ./nix.nix pkgs;
                sway = import ./sway.nix pkgs;
                godot = import ./godot.nix pkgs;
            }
            // import ./examples pkgs;
        };
}
