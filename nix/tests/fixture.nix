{
    pkgs,
    fixture,
    target,
    buildSystem,
}:
let
    graph = pkgs.stdenv.mkDerivation {
        name = "nixja-${buildSystem}-${fixture}-targets.drv";
        src = ../../tests/data + "/${fixture}";
        builder = "${pkgs.bash}/bin/bash";
        args = [
            "-e"
            "-c"
            ''
                cp -r "$src" source
                chmod -R u+w source
                cd source
                ${
                    if buildSystem == "cmake" then
                        "cmake -S . -B build -G Ninja"
                    else if buildSystem == "meson" then
                        "meson setup build"
                    else
                        "true"
                }
                nixja -C ${if buildSystem == "ninja" then "." else "build"} ${pkgs.lib.escapeShellArg target}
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
                pkgs.meson
                pkgs.ninja
                pkgs.pkg-config
                pkgs.llvmPackages_22.clang
            ]
        );
        CC = "${pkgs.llvmPackages_22.clang}/bin/clang";
        CXX = "${pkgs.llvmPackages_22.clang}/bin/clang++";
        CMAKE_PREFIX_PATH = "${pkgs.fmt.dev}";
        PKG_CONFIG_PATH = "${pkgs.fmt.dev}/lib/pkgconfig";
    };
    built = builtins.outputOf graph.outPath "out";
in
pkgs.stdenv.mkDerivation {
    name = "nixja-${buildSystem}-${fixture}";
    dontUnpack = true;
    installPhase = ''
        mkdir -p "$out"
        cp -r ${built}/. "$out/"
    '';
}
