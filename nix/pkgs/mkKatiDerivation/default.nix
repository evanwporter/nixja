{
    lib,
    kati,
    mkNinjaDerivation,
}:

{
    nativeBuildInputs ? [ ],
    katiFlags ? [ ],
    ...
}@args':

mkNinjaDerivation (
    (removeAttrs args' [ "katiFlags" ])
    // {
        nativeBuildInputs = [
            kati
        ]
        ++ nativeBuildInputs;

        configurePhase =
            args'.configurePhase or ''
                runHook preConfigure
                runHook preKati

                ckati --ninja ${lib.escapeShellArgs katiFlags}

                runHook postKati
                runHook postConfigure
            '';
    }
)
