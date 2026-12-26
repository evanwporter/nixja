# TODO: Combine with my others.
{
    lib,
    coreutils,
    findutils,
    which,
    bash,
    gnused,
    cmake,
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
    target,
    nativeBuildInputs ? [ ],
    ...
}
# args is a reference to the entire set of arguments passed to this function
@args':

let
    ninjaDrv = stdenv.mkDerivation (
        args'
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
                cmake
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
                nixjaSourceRoot="$PWD"
                export NIX_CONFIG="extra-experimental-features = nix-command ca-derivations dynamic-derivations"
            '';

            buildPhase = ''
                runHook preBuild
                nixjaBuildDir="$PWD"
                cd "$nixjaSourceRoot"
                nixja -C "$nixjaBuildDir" ${lib.escapeShellArg target}
                runHook postBuild
            '';

            cmakeFlags = (args'.cmakeFlags or [ ]) ++ [ "-GNinja" ];
            dontUseCmakeBuild = true;
            dontUseCmakeInstall = true;
            dontUseCmakeCheck = true;

            # stdenv adds a -rpath with a self reference but self references are not
            # allowed by text output.
            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            passthru = {
                target = builtins.outputOf ninjaDrv.outPath "out";
            };

            NIXJA_BASH = "${bash}/bin/bash";
        }
    );

in
ninjaDrv
