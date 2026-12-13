{ lib, ... }:
{
    perSystem = { pkgs, ... }:
        let
            examples = {
                hello = { expected = "Hello dynamic derivations!"; };
                header = { expected = "Hello header example!"; };
                multi-source = { expected = "Hello multi-source example!"; };
                shared-lib = { expected = "Hello shared-lib example!"; };
                run-script = { expected = "Hello run-script example!"; };
                dynamic-deps = { expected = "Hello dynamic-deps example!"; };
                generated-header = { expected = "Hello generated header example!"; };
                generated-tool = { expected = "Hello generated tool!"; };
                fmt-lib = { expected = "hello world there"; };
                fmt-pch = { expected = "hello pch world there"; };
                phony = {
                    executable = "main";
                    expected = "Hello from Nixja!\n42";
                    extraCheck = ''
                        "$built/tests" > actual-tests
                        printf '%s\n' 'All tests passed!' > expected-tests
                        cmp expected-tests actual-tests
                    '';
                };
            };
        in
        {
            checks = lib.optionalAttrs (builtins ? outputOf) (lib.mapAttrs' (
                name: { expected, executable ? "build/main", extraCheck ? "" }:
                lib.nameValuePair "example-${name}" (pkgs.runCommand "nixja-example-${name}-check" {
                    built = (builtins.getAttr "example-${name}" pkgs).target;
                } ''
                    "$built/${executable}" > actual
                    printf '%s\n' ${lib.escapeShellArg expected} > expected
                    cmp expected actual
                    ${extraCheck}
                    touch "$out"
                '')
            ) examples);
        };
}
