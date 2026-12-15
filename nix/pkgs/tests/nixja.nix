final:
final.mkCMakePackage {
    name = "test-nixja";
    inherit (final.nixja) src nativeBuildInputs buildInputs cmakeFlags;
    target = "nixja";
}
