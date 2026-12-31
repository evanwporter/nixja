final:
final.mkCMakeDerivation {
    name = "ninja";
    src = final.ninja.src;
    cmakeFlags = [ "-DBUILD_TESTING=OFF" ];
    nativeBuildInputs = [ final.gnused ];
}
