{
    lib,
    coreutils,
    findutils,
    which,
    bash,
    kati,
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
    katiFlags ? [ ],
    ...
}@args':
let
    graph = stdenv.mkDerivation (
        (removeAttrs args' [
            "target"
            "katiFlags"
        ])
        // {
            name = "${name}.drv";
            out = "/nonexistent";
            nativeBuildInputs = [
                coreutils
                findutils
                which
                bash
                kati
                nix
                ninja
                nixja
                nixja-scan-deps
                nixja-task
                patchelf
            ]
            ++ nativeBuildInputs;
            requiredSystemFeatures = [ "builder-rpc-v0" ];
            phases = [
                "unpackPhase"
                "patchPhase"
                "configurePhase"
                "buildPhase"
            ];
            configurePhase = ''
                runHook preConfigure
                runHook preKati
                ckati --ninja ${lib.escapeShellArgs katiFlags} ${lib.escapeShellArg target}
                runHook postConfigure
            '';
            buildPhase = ''
                runHook preBuild
                export NIX_CONFIG="''${NIX_CONFIG:+$NIX_CONFIG
                }extra-experimental-features = nix-command ca-derivations dynamic-derivations"
                nixja ${lib.escapeShellArg target}
                runHook postBuild
            '';
            NIX_NO_SELF_RPATH = true;
            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";
            passthru = (args'.passthru or { }) // {
                target = builtins.outputOf graph.outPath "out";
            };
            NIXJA_BASH = "${bash}/bin/bash";
        }
    );
in
graph
