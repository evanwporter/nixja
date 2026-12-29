pkgs:
pkgs.mkCMakeDerivation {
    name = "slang-server";
    inherit (pkgs.slang-server)
        src
        buildInputs
        nativeBuildInputs
        cmakeFlags
        ;

    # The generator writes this header, but upstream's CMake output list omits
    # it. Declare it so it is available to independently built scan edges.
    # TODO: Remove once the following is merged
    # https://github.com/MikePopoloski/slang/pull/2282
    postPatch = ''
        # Keep build output paths independent of the installation prefix.
        substituteInPlace CMakeLists.txt \
            --replace-fail 'set(''${var} ''${CMAKE_CURRENT_BINARY_DIR}/''${CMAKE_INSTALL_BINDIR})' \
                'set(''${var} ''${CMAKE_CURRENT_BINARY_DIR}/bin)' \
            --replace-fail 'set(''${var} ''${CMAKE_CURRENT_BINARY_DIR}/''${CMAKE_INSTALL_LIBDIR})' \
                'set(''${var} ''${CMAKE_CURRENT_BINARY_DIR}/lib)'

        substituteInPlace external/slang/source/CMakeLists.txt \
            --replace-fail 'OUTPUT ''${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/AllDiags.h' \
                'OUTPUT ''${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/AnalysisDiags.h ''${CMAKE_CURRENT_BINARY_DIR}/slang/diagnostics/AllDiags.h'
    '';
}
