{
    lib,
    coreutils,
    findutils,
    gnused,
    which,
    bash,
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
    nativeBuildInputs ? [ ],
    ninjaFlags ? [ ],
    ...
}@args':

let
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
        "ninjaFlags"
    ];

    commonNativeBuildInputs = [
        coreutils
        findutils
        which
        gnused
        ninja
    ]
    ++ nativeBuildInputs;

    # Record the source root before configuration changes directories.
    preConfigure = ''
        nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
    ''
    + (args'.preConfigure or "");

    # Generate the dynamic derivation graph.
    graph = stdenv.mkDerivation (
        generatorArgs
        // {
            name = "${name}.drv";

            # Unfortunately stdenv's `genericBuild` assumes the `out` variable is set.
            # That is generally a reasonable assumption as it is handled by nix,
            # but it is intentionally left unset when running with `builder-rpc-v0`.
            # For basic programs it is possible to avoid this hack by running `builtins.derivation`
            # directly, without nixpkgs.
            # For more complex programs, however, stdenv is necessary to run hooks, such as from `pkg-config`.
            out = "/build/nixja-install-dir";

            nativeBuildInputs = commonNativeBuildInputs ++ [
                nix
                nixja
                nixja-scan-deps
                nixja-task
                patchelf
            ];

            requiredSystemFeatures = (args'.requiredSystemFeatures or [ ]) ++ [ "builder-rpc-v0" ];

            phases = [
                "unpackPhase"
                "patchPhase"
                "configurePhase"
                "buildPhase"
            ];

            preConfigure = preConfigure + ''
                export NIX_CONFIG="''${NIX_CONFIG:+$NIX_CONFIG
                }extra-experimental-features = nix-command ca-derivations dynamic-derivations"
            '';

            buildPhase = ''
                runHook preBuild

                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"
                nixjaBuildDir="$PWD"

                realpath --relative-to="$NIX_BUILD_TOP" "$nixjaSourceRoot" > "$nixjaSourceRoot/.nixja-source-dir"
                realpath --relative-to="$nixjaSourceRoot" "$nixjaBuildDir" > "$nixjaSourceRoot/.nixja-build-dir"

                cd "$nixjaSourceRoot"

                nixja -C "$nixjaBuildDir" ${lib.escapeShellArgs ninjaFlags}

                cd "$nixjaBuildDir"

                runHook postBuild
            '';

            # stdenv adds a -rpath with a self reference but self references are not
            # allowed by text output.
            NIX_NO_SELF_RPATH = true;

            __contentAddressed = true;
            outputHashMode = "text";
            outputHashAlgo = "sha256";

            # This is used so nixja can find the bash program
            NIXJA_BASH = "${bash}/bin/bash";

            NIXJA_CC_TYPE =
                if stdenv.cc.isGNU then
                    "gcc"
                else if stdenv.cc.isClang then
                    "clang"
                else
                    "unknown";

            NIXJA_CC_VERSION = stdenv.cc.version;
        }
    );

    artifacts = builtins.outputOf graph.outPath "out";

    # Conventional package derivation.
    package = stdenv.mkDerivation (
        args'
        // {
            inherit name;

            nativeBuildInputs = commonNativeBuildInputs;

            nixjaArtifacts = artifacts;

            phases = [
                "nixjaRestorePhase"
                "checkPhase"
                "installPhase"
                "fixupPhase"
                "installCheckPhase"
            ];

            # Phase where the source directory output by graph is copied to be under NIX_BUILD_TOP
            # The source directory contains everything including the configured files and all build artifacts
            nixjaRestorePhase = ''
                nixjaSourceRoot="$NIX_BUILD_TOP/$(cat "$nixjaArtifacts/.nixja-source-dir")"
                mkdir -p "$nixjaSourceRoot"
                cp -a --no-preserve=ownership "$nixjaArtifacts/." "$nixjaSourceRoot/"
                chmod -R u+w "$nixjaSourceRoot"
                cd "$nixjaSourceRoot/$(cat "$nixjaSourceRoot/.nixja-build-dir")"
            '';

            # Install Phase consists of running the standard install command (ie: cmake --install .)
            # This installs it under nixja-install-dir as set in `graph`. Then we copy the the nixja-install-dir to out
            # TODO: Can we symlink $out to nixja-install-dir?
            installPhase = ''
                nixjaFinalOut="$out"
                out="$NIX_BUILD_TOP/nixja-install-dir"
                export out
                ${args'.installPhase or "installPhase"}
                cp -a "$out" "$nixjaFinalOut"
                out="$nixjaFinalOut"
                export out
            '';

            passthru = (args'.passthru or { }) // {
                generator = graph;
            };
        }
    );

in
package
