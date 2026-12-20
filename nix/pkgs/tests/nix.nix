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
    preConfigure = ''
        nixjaSourceRoot="$(cd ../.. && pwd -P)"
    '';
}
