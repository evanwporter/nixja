final:
final.mkMesonPackage {
    name = "test-noctalia";
    inherit (final.noctalia)
        src
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "noctalia";
}
