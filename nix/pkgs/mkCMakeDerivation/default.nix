{
    coreutils,
    findutils,
    gnused,
    which,
    bash,
    cmake,
    nix,
    ninja,
    nixja,
    nixja-scan-deps,
    nixja-task,
    patchelf,
    stdenv,
}:

{
    name ? "${args'.pname}-${args'.version}",
    src,
    nativeBuildInputs ? [ ],
    ...
}@args':

let
    # Attributes only relevant to the final package.
    generatorArgs = removeAttrs args' [
        "doCheck"
        "checkPhase"
        "preCheck"
        "postCheck"
        "nativeCheckInputs"
        "checkInputs"
        "doInstallCheck"
        "installCheckPhase"
        "preInstallCheck"
        "postInstallCheck"
        "nativeInstallCheckInputs"
        "installCheckInputs"
        "installPhase"
        "preInstall"
        "postInstall"
        "fixupPhase"
        "preFixup"
        "postFixup"
        "passthru"
    ];

    # Generates the dynamic derivation graph.
    ninjaDrv = stdenv.mkDerivation (
        generatorArgs
        // {
            name = "${name}.drv";

            # stdenv assumes out is set, but builder-rpc-v0
            # intentionally leaves it unset.
            out = "/nonexistent";

            nativeBuildInputs = [
                coreutils
                findutils
                which
                cmake
                nix
                ninja
                nixja
                nixja-scan-deps
                nixja-task
                patchelf
                gnused
            ]
            ++ nativeBuildInputs;

            cmakeGenerator = "Ninja";

            requiredSystemFeatures = [ "builder-rpc-v0" ];

            phases = [
                "unpackPhase"
                "patchPhase"
                "configurePhase"
                "buildPhase"
            ];

            preConfigure = (args'.preConfigure or "") + ''
                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"

                export NIX_CONFIG="extra-experimental-features = nix-command ca-derivations dynamic-derivations"
            '';

            buildPhase = ''
                runHook preBuild

                nixjaBuildDir="$PWD"
                cd "$nixjaSourceRoot"

                nixja -C "$nixjaBuildDir"

                cd "$nixjaBuildDir"

                runHook postBuild
            '';

            # Text outputs cannot contain self references.
            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            NIXJA_BASH = "${bash}/bin/bash";
        }
    );

    # Realizes the dynamically generated derivation.
    builtTarget = builtins.outputOf ninjaDrv.outPath "out";

    # Conventional package derivation.
    packageDrv = stdenv.mkDerivation (
        args'
        // {
            inherit name;

            nativeBuildInputs = [
                coreutils
                findutils
                which
                cmake
                ninja
                gnused
            ]
            ++ nativeBuildInputs;

            cmakeGenerator = "Ninja";

            nixjaBuiltTarget = builtTarget;

            preConfigure = (args'.preConfigure or "") + ''
                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
            '';

            # Restore artifacts instead of compiling again.
            buildPhase = ''
                runHook preBuild

                cp -a --no-preserve=ownership \
                    "$nixjaBuiltTarget/." \
                    "$nixjaSourceRoot/"

                chmod -R u+w "$nixjaSourceRoot"

                runHook postBuild
            '';

            passthru = (args'.passthru or { }) // {
                generator = ninjaDrv;
                target = builtTarget;
            };
        }
    );

in
packageDrv
