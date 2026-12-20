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
    staticExplicitInputsOnly ? false,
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
        NIXJA_STATIC_EXPLICIT_INPUTS_ONLY = if staticExplicitInputsOnly then "1" else "0";
        PATH = lib.makeBinPath (corePackages ++ [ nixja ]);
        requiredSystemFeatures = [ "builder-rpc-v0" ];
        __contentAddressed = true;
        outputHashMode = "text";
        outputHashAlgo = "sha256";
    };
in
graph // { target = builtins.outputOf graph.outPath "out"; }
