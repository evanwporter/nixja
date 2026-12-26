{
    coreutils,
    findutils,
    gnused,
    which,
    bash,
    meson,
    nix,
    ninja,
    nixja,
    nixja-scan-deps,
    nixja-task,
    patchelf,
    stdenv,
}:

{
    name ? "${args'.pname}-${args'.version}",
    src,
    nativeBuildInputs ? [ ],
    ...
}
# args is a reference to the entire set of arguments passed to this function
@args':

let
    # Attributes only relevant to the final package.
    generatorArgs = removeAttrs args' [
        "doCheck"
        "checkPhase"
        "preCheck"
        "postCheck"
        "nativeCheckInputs"
        "checkInputs"
        "doInstallCheck"
        "installCheckPhase"
        "preInstallCheck"
        "postInstallCheck"
        "nativeInstallCheckInputs"
        "installCheckInputs"
        "installPhase"
        "preInstall"
        "postInstall"
        "fixupPhase"
        "preFixup"
        "postFixup"
        "passthru"
    ];

    # Generates the dynamic derivation graph.
    ninjaDrv = stdenv.mkDerivation (
        generatorArgs
        // {
            name = "${name}.drv";

            # Unfortunately stdenv's `genericBuild` assumes the `out` variable is set.
            # That is generally a reasonable assumption as it is handled by nix,
            # but it is intentionally left unset when running with `builder-rpc-v0`.
            # For basic programs it is possible to avoid this hack by running `builtins.derivation`
            # directly, without nixpkgs.
            # For more complex programs, however, stdenv is necessary to run hooks, such as from `pkg-config`.
            out = "/nonexistent";

            nativeBuildInputs = [
                coreutils
                findutils
                which
                meson
                nix
                ninja
                nixja
                nixja-scan-deps
                nixja-task
                patchelf
                gnused
            ]
            ++ nativeBuildInputs;

            requiredSystemFeatures = [ "builder-rpc-v0" ];

            phases = [
                "unpackPhase"
                "patchPhase"
                "configurePhase"
                "buildPhase"
            ];

            preConfigure = (args'.preConfigure or "") + ''
                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"

                export NIX_CONFIG="extra-experimental-features = nix-command ca-derivations dynamic-derivations"
            '';

            buildPhase = ''
                runHook preBuild

                nixjaBuildDir="$PWD"
                cd "$nixjaSourceRoot"

                nixja -C "$nixjaBuildDir"

                runHook postBuild
            '';

            dontUseMesonInstall = true;
            dontUseMesonCheck = true;

            # stdenv adds a -rpath with a self reference but self references are not
            # allowed by text output.
            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            NIXJA_BASH = "${bash}/bin/bash";
        }
    );

    # Realizes the dynamically generated derivation.
    builtTarget = builtins.outputOf ninjaDrv.outPath "out";

    # Conventional package derivation.
    packageDrv = stdenv.mkDerivation (
        args'
        // {
            inherit name;

            nativeBuildInputs = [
                coreutils
                findutils
                which
                meson
                ninja
                gnused
            ]
            ++ nativeBuildInputs;

            nixjaBuiltTarget = builtTarget;

            preConfigure = (args'.preConfigure or "") + ''
                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
            '';

            # Restore the artifacts produced by Nixja instead of
            # compiling the project again.
            buildPhase = ''
                runHook preBuild

                cp -a --no-preserve=ownership \
                    "$nixjaBuiltTarget/." \
                    "$nixjaSourceRoot/"

                chmod -R u+w "$nixjaSourceRoot"

                runHook postBuild
            '';

            passthru = (args'.passthru or { }) // {
                generator = ninjaDrv;
                target = builtTarget;
            };
        }
    );

in
packageDrv
