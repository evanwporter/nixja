final:
final.mkCMakePackage {
    name = "test-ninja";
    NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = 1;
    src = final.ninja.src;
    target = "ninja";
    cmakeFlags = [ "-DBUILD_TESTING=OFF" ];
    nativeBuildInputs = [ final.gnused ];
    NIXJA_SRC = [ "${final.gnused}" ];
}
