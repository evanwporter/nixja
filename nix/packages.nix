{
    inputs,
    ...
}:
{
    perSystem = { pkgs, system, ... }: {
        packages = {
            default = pkgs.nixja;
            inherit (pkgs)
                nixja
                nixja-scan-deps
                nixja-task
                ;
        };

        apps = {
            default = {
                type = "app";
                program = "${pkgs.nixja}/bin/nixja";
            };
            nixja = {
                type = "app";
                program = "${pkgs.nixja}/bin/nixja";
            };
            nixja-scan-deps = {
                type = "app";
                program = "${pkgs.nixja-scan-deps}/bin/nixja-scan-deps";
                meta.description = "Wrapper over clang-scan-deps. Responsible for discovering the dependencies of every C++ source file.";
            };
            nixja-task = {
                type = "app";
                program = "${pkgs.nixja-task}/bin/nixja-task";
            };
        };

        # The examples are dynamic derivations, which can only be instantiated
        # when the `dynamic-derivations` experimental feature is enabled (probed
        # via the feature-gated `builtins.outputOf`).
        legacyPackages = pkgs.lib.optionalAttrs (builtins ? outputOf) {
            example-hello = pkgs.example-hello.target;
            example-header = pkgs.example-header.target;
            example-embed = pkgs.example-embed.target;
            example-multi-source = pkgs.example-multi-source.target;
            example-shared-lib = pkgs.example-shared-lib.target;
            example-run-script = pkgs.example-run-script.target;
            example-cd-script = pkgs.example-cd-script.target;
            example-dynamic-deps = pkgs.example-dynamic-deps.target;
            example-generated-header = pkgs.example-generated-header.target;
            example-generated-tool = pkgs.example-generated-tool.target;
            example-fmt-lib = pkgs.example-fmt-lib.target;
            example-fmt-pch = pkgs.example-fmt-pch.target;
            example-phony = pkgs.example-phony.target;
        };
    };
}
