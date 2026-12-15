{
    pkgs,
    nixja-src,
}:
pkgs.stdenv.mkDerivation {
    name = "nixja";

    src = nixja-src;

    nativeBuildInputs = pkgs.corePackages ++ [
        pkgs.cmake
        pkgs.makeWrapper
        pkgs.pkg-config
    ];

    buildInputs = with pkgs; [
        argparse
        libninja
        libpatchelf
        fmt
        spdlog
        libblake3
        nlohmann_json
        nix
        llvmPackages_22.llvm
        llvmPackages_22.clang
        llvmPackages_22.clang-unwrapped
        tree-sitter
        tree-sitter-bash
    ];

    buildFlags = [ "nixja" ];

    cmakeFlags = [
        "-DNIXJA_BUILD_TESTS=OFF"
        "-DNIXJA_BUILD_COMPONENT=nixja"
        "-DnixjaScanDeps=${pkgs.nixja-scan-deps}/bin/nixja-scan-deps"
        "-DnixjaTask=${pkgs.nixja-task}/bin/nixja-task"
    ];

    installPhase = ''
        runHook preInstall
        install -Dm755 src/nixja/nixja "$out/bin/nixja"
        runHook postInstall
    '';

    postFixup = ''
        wrapProgram $out/bin/nixja \
        --prefix PATH : ${
            pkgs.lib.makeBinPath [
                pkgs.nix
                pkgs.nixja-scan-deps
                pkgs.nixja-task
            ]
        }:${pkgs.corePath}
    '';
}
