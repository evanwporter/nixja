{ mkMesonDerivation }:

mkMesonDerivation {
    pname = "nixja-demo";
    version = "0.1.0";
    src = ./src;

    # Meson's logs and introspection data contain timestamps and other
    # nondeterministic configuration details that are not needed by nixja.
    postConfigure = ''
        rm -rf meson-info meson-logs meson-private
    '';

    installPhase = ''
        runHook preInstall
        install -Dm755 main "$out/bin/main"
        runHook postInstall
    '';
}
