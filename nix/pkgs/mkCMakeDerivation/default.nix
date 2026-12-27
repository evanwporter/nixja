{
    cmake,
    mkNinjaDerivation,
}:

{
    nativeBuildInputs ? [ ],
    ...
}@args:

mkNinjaDerivation (
    args
    // {
        nativeBuildInputs = [
            cmake
        ]
        ++ nativeBuildInputs;

        cmakeGenerator = "Ninja";
    }
)
