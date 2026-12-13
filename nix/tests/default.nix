{ pkgs }:
let
    fixtures = {
        hello = {
            target = "hello";
            expected = "Hello dynamic derivations!";
        };
        header = {
            target = "hello";
            expected = "Hello header example!";
        };
        generated-header = {
            target = "main";
            expected = "Hello generated header example!";
        };
        multi-source = {
            target = "main";
            expected = "Hello multi-source example!";
        };
    };

    mkChecks =
        buildSystem:
        pkgs.lib.mapAttrs' (
            fixture: args:
            pkgs.lib.nameValuePair "${buildSystem}-${fixture}" (
                import ../../tests/nested-build.nix (
                    {
                        inherit pkgs fixture buildSystem;
                    }
                    // args
                )
            )
        ) fixtures;
in
mkChecks "cmake" // mkChecks "meson" // pkgs.lib.mapAttrs' (
    fixture: args:
    pkgs.lib.nameValuePair "nested-${fixture}" (import ../../tests/nested-build.nix (
        { inherit pkgs fixture; buildSystem = "cmake"; } // args
    ))
) fixtures
