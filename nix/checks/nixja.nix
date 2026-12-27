final:
final.mkCMakeDerivation {
    name = "test-nixja";
    NIXJA_STATIC_FULL_SOURCE = 0;
    inherit (final.nixja)
        src
        nativeBuildInputs
        buildInputs
        cmakeFlags
        ;
    target = "nixja";
}
