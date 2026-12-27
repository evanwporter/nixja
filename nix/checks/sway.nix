pkgs:
pkgs.mkMesonDerivation {
    name = "sway";
    inherit (pkgs.sway)
        src
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
}
