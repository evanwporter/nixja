final:
let
    nix-cli = final.nix.nix-cli;
in
final.mkMesonPackage {
    name = "test-nix";
    # NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    inherit (nix-cli)
        src
        sourceRoot
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "nix";
    preConfigure = ''
        nixjaSourceRoot="$(cd ../.. && pwd -P)"
    '';
}
