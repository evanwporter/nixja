{
    lib,
    bash,
    corePackages,
    nixja,
    stdenv,
}:
{
    name,
    src,
    target,
}:
let
    graph = builtins.derivation {
        name = "${name}.drv";
        system = stdenv.hostPlatform.system;
        builder = "${bash}/bin/bash";
        args = [
            "-e"
            "-c"
            ''
                cp -R "$src" source
                chmod -R u+w source
                cd source
                nixja ${lib.escapeShellArg target}
            ''
        ];
        inherit src;
        PATH = lib.makeBinPath (corePackages ++ [ nixja ]);
        requiredSystemFeatures = [ "builder-rpc-v0" ];
        __contentAddressed = true;
        outputHashMode = "text";
        outputHashAlgo = "sha256";
    };
in
graph // { target = builtins.outputOf graph.outPath "out"; }
