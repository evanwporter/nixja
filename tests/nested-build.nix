{
    pkgs,
    fixture,
    target,
    expected,
}:
let
    graph = builtins.derivation {
        name = "nixja-targets.drv";
        system = pkgs.stdenv.hostPlatform.system;
        builder = "${pkgs.bash}/bin/bash";
        args = [
            "-e"
            "-c"
            ''
                cp -r "$src" source
                chmod -R u+w source
                cd source
                cmake -S . -B build -G Ninja
                nixja -C build ${target}
            ''
        ];
        __contentAddressed = true;
        outputHashMode = "text";
        outputHashAlgo = "sha256";
        requiredSystemFeatures = [ "builder-rpc-v0" ];
        PATH = pkgs.lib.makeBinPath (
            pkgs.corePackages
            ++ [
                pkgs.nixja
                pkgs.cmake
                pkgs.ninja
                pkgs.llvmPackages_22.clang
            ]
        );
        CC = "${pkgs.llvmPackages_22.clang}/bin/clang";
        CXX = "${pkgs.llvmPackages_22.clang}/bin/clang++";
        src = ./data + "/${fixture}";
    };
    built = builtins.outputOf graph.outPath "out";
in
pkgs.runCommand "nixja-nested-${fixture}-check" { inherit built; } ''
    printf '%s\n' ${pkgs.lib.escapeShellArg expected} > expected
    "$built/build/${target}" > actual
    cmp expected actual
    touch "$out"
''
