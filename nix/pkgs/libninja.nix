{ pkgs, ninja }:
ninja.overrideAttrs (old: {
    pname = "libninja";
    version = "unstable-3ccb227";
    src = pkgs.fetchFromGitHub {
        owner = "ninja-build";
        repo = "ninja";
        rev = "3ccb2270e8ef5a84bb31c4651c0df84440f30362";
        hash = "sha256-3X+16Gs/twpEAEmLEhk9cZU0lPrUFxYD799VTgZAtGs=";
    };
    patches = [ ];
    postPatch = "";
    nativeBuildInputs = [ pkgs.cmake ];
    setupHook = null;
    configurePhase = ''
        runHook preConfigure
        cmake -S . -B build -DNINJA_BUILD_BINARY=OFF -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Debug
        runHook postConfigure
    '';
    buildPhase = ''
        runHook preBuild
        cmake --build build --target libninja libninja-re2c -j$NIX_BUILD_CORES
        find build/CMakeFiles/libninja.dir build/CMakeFiles/libninja-re2c.dir -name '*.o' -print0 | xargs -0 $AR qc libninja.a
        $RANLIB libninja.a
        runHook postBuild
    '';
    installPhase = ''
        runHook preInstall
        install -Dm644 libninja.a $out/lib/libninja.a
        mkdir -p $out/include/ninja
        cp src/*.h $out/include/ninja/
        cp -R src/third_party $out/include/ninja/
        runHook postInstall
    '';
    doCheck = false;
})
