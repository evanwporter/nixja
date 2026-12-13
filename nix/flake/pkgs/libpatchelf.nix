{ pkgs, patchelf }:
patchelf.overrideAttrs (old: {
    pname = "libpatchelf";
    version = "0.19.3";
    src = pkgs.fetchFromGitHub {
        owner = "NixOS";
        repo = "patchelf";
        rev = "2b4b49d36b62690860414dd127f567be4f1f3208";
        hash = "sha256-jeHuH5wi8yEs148ApY636xkVhp4jT5tRZHTluW4AQtY=";
    };
    patches = [ ../../../external/libpatchelf.patch ];
    nativeBuildInputs = [ pkgs.cmake ];
    setupHook = null;
    cmakeFlags = [ "-DBUILD_TESTING=OFF" ];
    doCheck = false;
})
