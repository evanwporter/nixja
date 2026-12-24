final:
final.mkMesonPackage {
    name = "test-systemd";
    inherit (final.systemd)
        src
        sourceRoot
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "systemd";
}
