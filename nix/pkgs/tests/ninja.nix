final:
final.mkCMakePackage {
    name = "test-ninja";
    src = final.ninja.src;
    target = "ninja";
    cmakeFlags = [ "-DBUILD_TESTING=OFF" ];
    nativeBuildInputs = [ final.sed ];
    NIXJA_SRC = [ "${final.sed}" ];
}
