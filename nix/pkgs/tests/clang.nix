final:
let
    clang = final.llvmPackages_22.clang-unwrapped;
in
final.mkCMakePackage {
    name = "test-clang";
    inherit (clang)
        src
        sourceRoot
        nativeBuildInputs
        buildInputs
        cmakeFlags
        ;
    target = "clang";
}
