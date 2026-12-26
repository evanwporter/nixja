final: prev:
final.mkMesonDerivation {
    name = "noctalia";
    inherit (prev.noctalia)
        src
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
}
