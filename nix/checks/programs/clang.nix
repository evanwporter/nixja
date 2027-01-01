pkgs:
let
    clang = pkgs.llvmPackages_22.clang-unwrapped;
in
pkgs.mkCMakeDerivation {
    name = "clang";
    inherit (clang)
        src
        sourceRoot
        nativeBuildInputs
        buildInputs
        cmakeFlags
        ;
}
