final:
final.mkCMakePackage {
    name = "test-ninja";
    src = final.ninja.src;
    target = "ninja";
    cmakeFlags = [ "-DBUILD_TESTING=OFF" ];
    nativeBuildInputs = [ final.gnused ];
    NIXJA_SRC = [ "${final.gnused}" ];
}
