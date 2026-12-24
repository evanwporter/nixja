final:
final.mkMesonPackage {
    name = "test-systemd";
    inherit (final.systemd)
        src
        buildInputs
        nativeBuildInputs
        mesonFlags
        ;
    target = "systemd";
}
