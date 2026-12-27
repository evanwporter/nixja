{
    meson,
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
            meson
        ]
        ++ nativeBuildInputs;
    }
)
