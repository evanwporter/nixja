{
    pkgs,
    self,
    tree-sitter-bash,
}:
pkgs.stdenv.mkDerivation {
    name = "nixja-task";
    src = self;

    nativeBuildInputs = pkgs.corePackages ++ [
        pkgs.cmake
        pkgs.pkg-config
    ];

    buildInputs = [
        pkgs.argparse
        pkgs.libninja
        pkgs.libpatchelf
        pkgs.fmt
        pkgs.spdlog
        pkgs.libblake3
        pkgs.nlohmann_json
        pkgs.nix
        pkgs.llvmPackages_22.llvm
        pkgs.llvmPackages_22.clang
        pkgs.llvmPackages_22.clang-unwrapped
        pkgs.tree-sitter
        (tree-sitter-bash pkgs)
    ];

    buildFlags = [ "nixja-task" ];
    cmakeFlags = [ "-DNIXJA_BUILD_TESTS=OFF" ];

    installPhase = ''
        					runHook preInstall
        					install -Dm755 src/nixja-task/nixja-task "$out/bin/nixja-task"
        					runHook postInstall
    '';
}
