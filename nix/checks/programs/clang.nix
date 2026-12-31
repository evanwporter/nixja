final:
let
    clang = final.llvmPackages_22.clang-unwrapped;
in
final.mkCMakeDerivation {
    name = "clang";
    inherit (clang)
        src
        sourceRoot
        nativeBuildInputs
        buildInputs
        cmakeFlags
        ;
}
