pkgs:
pkgs.mkMesonDerivation {
    name = "noctalia";
    inherit (pkgs.noctalia)
        src
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
}
