{
    pkgs,
    nixja-src,
}:
pkgs.stdenv.mkDerivation {
    name = "nixja-scan-deps";

    src = nixja-src;

    nativeBuildInputs = pkgs.corePackages ++ [
        pkgs.cmake
        pkgs.makeWrapper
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
        pkgs.tree-sitter-bash
    ];

    cmakeFlags = [
        "-DNIXJA_BUILD_TESTS=OFF"
        "-DNIXJA_BUILD_COMPONENT=nixja-scan-deps"
        "-DnixjaTask=${pkgs.nixja-task}/bin/nixja-task"
    ];
    buildFlags = [ "nixja-scan-deps" ];

    installPhase = ''
        						runHook preInstall
        						install -Dm755 src/nixja-scan-deps/nixja-scan-deps "$out/bin/nixja-scan-deps"
        						runHook postInstall
    '';

    postFixup = ''
                                # Match the system include environment used by nixpkgs' clang tools.
                                includePaths() {
                                    local language="$1" path="" after="" flag
                                    shift
                                    while (( $# )); do
                                        flag="$1"
                                        shift
                                        case "$flag" in
                                            -isystem) path="''${path:+$path:}$1"; shift ;;
                                            -cxx-isystem)
                                                if [[ "$language" == c++ ]]; then
                                                    path="''${path:+$path:}$1"
                                                fi
                                                shift ;;
                                            -idirafter) after="''${after:+$after:}$1"; shift ;;
                                        esac
                                    done
                                    printf '%s' "''${path}''${path:+''${after:+:}}''${after}"
                                }
                                libcFlags=$(cat ${pkgs.llvmPackages_22.clang}/nix-support/libc-cflags)
                                cxxFlags=$(cat ${pkgs.llvmPackages_22.clang}/nix-support/libcxx-cxxflags)
                                cIncludes=$(includePaths c $libcFlags)
                                cxxIncludes=$(includePaths c++ $cxxFlags $libcFlags)
        						wrapProgram $out/bin/nixja-scan-deps \
        							--prefix PATH : ${pkgs.corePath} \
                                                    --prefix C_INCLUDE_PATH : "$cIncludes" \
                                                    --prefix CPLUS_INCLUDE_PATH : "$cxxIncludes"
    '';
}
