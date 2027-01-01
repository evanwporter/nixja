pkgs:
let
    clang = pkgs.llvmPackages_22.clang-unwrapped;
in
pkgs.mkCMakePackage {
    name = "clang";
    inherit (clang)
        src
        sourceRoot
        nativeBuildInputs
        buildInputs
        cmakeFlags
        ;
}
