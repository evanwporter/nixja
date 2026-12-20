final:
final.mkCMakePackage {
    name = "test-nixja";
    NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    inherit (final.nixja) src nativeBuildInputs buildInputs cmakeFlags;
    target = "nixja";
}
