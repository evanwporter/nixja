final:
final.mkMesonPackage {
    name = "test-systemd";
    inherit (final.systemd)
        src
        buildInputs
        nativeBuildInputs
        ;

    __structuredAttrs = true;
    strictDeps = true;

    target = "systemd";
}
