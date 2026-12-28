{ ... }:
{
    perSystem =
        { pkgs, ... }:
        {
            # TODO: Auto import every nix file
            checks = {
                nixja = import ./nixja.nix pkgs;
                noctalia = import ./noctalia.nix pkgs;
                # clang = import ./clang.nix pkgs;
                ninja = import ./ninja.nix pkgs;
                nix = import ./nix.nix pkgs;
                slang-server = import ./slang-server.nix pkgs;
            }
            // import ./examples pkgs;
        };
}
