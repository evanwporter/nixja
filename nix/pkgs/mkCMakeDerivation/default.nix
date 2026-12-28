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

        # Running the configured cmake install script doesn't rebuild. Running the
        # ninja `INSTALL` target does rebuild
        installPhase =
            args.installPhase or ''
                runHook preInstall
                cmake --install .
                runHook postInstall
            '';
    }
)
