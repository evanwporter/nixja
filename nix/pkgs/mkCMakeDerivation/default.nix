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

        CMAKE_GENERATOR = "Ninja";
    }
)
