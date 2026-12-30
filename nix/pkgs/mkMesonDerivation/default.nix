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

        # installPhase is set too mesonInstallPhase during the configurationPhase for meson.
        # Unfortuantely we run the configurationPhase in a seperate derivation from the
        # installPhase.
        installPhase = args.installPhase or "mesonInstallPhase";
    }
)
