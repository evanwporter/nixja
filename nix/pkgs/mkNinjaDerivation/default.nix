{
    lib,
    coreutils,
    findutils,
    gnused,
    which,
    bash,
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
    nativeBuildInputs ? [ ],
    ninjaFlags ? [ ],
    ...
}@args':

let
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
        "ninjaFlags"
    ];

    commonNativeBuildInputs = [
        coreutils
        findutils
        which
        gnused
        ninja
    ]
    ++ nativeBuildInputs;

    # Record the source root before configuration changes directories.
    preConfigure = ''
        nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
    ''
    + (args'.preConfigure or "");

    # Generate the dynamic derivation graph.
    graph = stdenv.mkDerivation (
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

            nativeBuildInputs = commonNativeBuildInputs ++ [
                nix
                nixja
                nixja-scan-deps
                nixja-task
                patchelf
            ];

            requiredSystemFeatures = (args'.requiredSystemFeatures or [ ]) ++ [ "builder-rpc-v0" ];

            phases = [
                "unpackPhase"
                "patchPhase"
                "configurePhase"
                "buildPhase"
            ];

            preConfigure = preConfigure + ''
                export NIX_CONFIG="''${NIX_CONFIG:+$NIX_CONFIG
                }extra-experimental-features = nix-command ca-derivations dynamic-derivations"
            '';

            buildPhase = ''
                runHook preBuild

                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
                nixjaBuildDir="$PWD"

                cd "$nixjaSourceRoot"

                nixja -C "$nixjaBuildDir" ${lib.escapeShellArgs ninjaFlags}

                cd "$nixjaBuildDir"

                runHook postBuild
            '';

            # stdenv adds a -rpath with a self reference but self references are not
            # allowed by text output.
            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            # This is used so nixja can find the bash program
            NIXJA_BASH = "${bash}/bin/bash";

            NIXJA_CC_TYPE =
                if stdenv.cc.isGNU then
                    "gcc"
                else if stdenv.cc.isClang then
                    "clang"
                else
                    "unknown";

            NIXJA_CC_VERSION = stdenv.cc.version;
        }
    );

    artifacts = builtins.outputOf graph.outPath "out";

    # Conventional package derivation.
    package = stdenv.mkDerivation (
        args'
        // {
            inherit name preConfigure;

            nativeBuildInputs = commonNativeBuildInputs;

            nixjaArtifacts = artifacts;

            # Restore the artifacts produced by the dynamic graph.
            buildPhase = ''
                runHook preBuild

                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"

                cp -a --no-preserve=ownership \
                    "$nixjaArtifacts/." \
                    "$nixjaSourceRoot/"

                chmod -R u+w "$nixjaSourceRoot"

                runHook postBuild
            '';

            passthru = (args'.passthru or { }) // {
                generator = graph;
            };
        }
    );

in
package
