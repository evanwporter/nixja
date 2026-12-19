final:
let
    nix-cli = final.nix.nix-cli;
in
final.mkMesonPackage {
    name = "test-nix";
    inherit (nix-cli)
        src
        sourceRoot
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "nix";

    # The dependency scanner needs the wrapper's include flags in the command.
    preConfigure = ''
        nixjaSourceRoot="$(cd ../.. && pwd -P)"
        export CXXFLAGS="''${NIX_CFLAGS_COMPILE:-} ''${CXXFLAGS:-}"
        unset NIX_CFLAGS_COMPILE
    '';
}
