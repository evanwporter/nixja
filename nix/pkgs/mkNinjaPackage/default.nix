{
    lib,
    corePackages,
    nixja,
    stdenv,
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

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";
        }
    );
in
graph // { target = builtins.outputOf graph.outPath "out"; }
