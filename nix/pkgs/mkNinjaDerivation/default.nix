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

            # This is our custom install location. Meson or CMake will be configured to use
            # this instead of cmake install directory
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

                # Corresponds to `source_root`
                nixjaSourceRoot="''${nixjaSourceRoot:-$PWD}"

                # Corresponds to `build_dir`
                nixjaBuildDir="$PWD"

                # Records where to restore the source tree under NIX_BUILD_TOP
                realpath --relative-to="$NIX_BUILD_TOP" "$nixjaSourceRoot" > "$nixjaBuildDir/.nixja-source-dir"

                # Records build directory relative to the source root
                realpath --relative-to="$nixjaSourceRoot" "$nixjaBuildDir" > "$nixjaBuildDir/.nixja-build-dir"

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

    # The entire source directory as outputted by ninja. Includes:
    #  * Source files
    #  * Build artifacts
    #  * Configuration files
    built_source = builtins.outputOf graph.outPath "out";

    # Conventional package derivation.
    package = stdenv.mkDerivation (
        args'
        // {
            inherit name;

            nativeBuildInputs = commonNativeBuildInputs;

            nixjaSource = built_source;

            phases = [
                "nixjaRestorePhase"
                "checkPhase"
                "installPhase"
                "fixupPhase"
                "installCheckPhase"
            ];

            # Phase where the `nixjaSource` is copied to be under NIX_BUILD_TOP
            nixjaRestorePhase = ''
                nixjaMetadataDir="$(dirname "$(find "$nixjaSource" -name .nixja-source-dir -print -quit)")"
                nixjaSourceRoot="$NIX_BUILD_TOP/$(cat "$nixjaMetadataDir/.nixja-source-dir")"
                nixjaBuildRelative="$(cat "$nixjaMetadataDir/.nixja-build-dir")"
                mkdir -p "$nixjaSourceRoot"
                cp -a --no-preserve=ownership "$nixjaSource/." "$nixjaSourceRoot/"
                chmod -R u+w "$nixjaSourceRoot"
                cd "$nixjaSourceRoot/$nixjaBuildRelative"
            '';

            # Install phase consists of running the standard install command (ie: cmake --install .)
            # This installs it under `/build/nixja-install-dir`. Then we copy the the nixja-install-dir
            # to out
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

            # Using ninja to install files causes a full rebuild since the files
            # were never build with ninja in the first place
            dontUseNinjaInstall = true;

            # Same thing for check hook
            dontUseNinjaCheck = true;

            passthru = (args'.passthru or { }) // {
                generator = graph;
            };
        }
    );

in
package
