final:
let
    nix-cli = final.nix.nix-cli;
in
final.mkMesonDerivation {
    name = "nix";
    # NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    inherit (nix-cli)
        src
        sourceRoot
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    ninjaFlags = [ "nix" ];
    preConfigure = ''
        nixjaSourceRoot="$(cd ../.. && pwd -P)"
    '';
}
