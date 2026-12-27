pkgs:
pkgs.mkCMakeDerivation {
    inherit (pkgs.godot)
        name
        src
        buildInputs
        nativeBuildInputs
        ;
}
