{
    lib,
    corePackages,
    nixja,
    stdenv,
    bash,
}:
{
    name,
    src,
    target,
    ...
}@args:
let
    graph = stdenv.mkDerivation (
        (removeAttrs args [ "target" ])
        // {
            name = "${name}.drv";

            # builder-rpc text outputs do not set $out, but stdenv needs it.
            out = "/nonexistent";

            nativeBuildInputs = corePackages ++ [ nixja ] ++ (args.nativeBuildInputs or [ ]);

            phases = [ "buildPhase" ];

            buildPhase = ''
                runHook preBuild

                cp -R "$src" source
                chmod -R u+w source
                cd source
                nixja ${lib.escapeShellArg target}

                runHook postBuild
            '';

            requiredSystemFeatures = [ "builder-rpc-v0" ] ++ (args.requiredSystemFeatures or [ ]);

            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            NIXJA_BASH = "${bash}/bin/bash";
        }
    );
in
graph // { target = builtins.outputOf graph.outPath "out"; }
