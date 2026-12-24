final:
final.mkMesonPackage {
    name = "test-noctalia";
    inherit (final.noctalia)
        src
        sourceRoot
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "noctalia";
}
