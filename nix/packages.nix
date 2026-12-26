{
    ...
}:
{
    perSystem = { pkgs, ... }: {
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
    };
}
