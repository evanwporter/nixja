{
    pkgs,
    name,
    built,
}:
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
    example = examples.${name};
    executable = example.executable or "build/main";
in
pkgs.runCommand "nixja-example-${name}-check" { inherit built; } ''
    "$built/${executable}" > actual
    printf '%s\n' ${pkgs.lib.escapeShellArg example.expected} > expected
    cmp expected actual
    ${example.extraCheck or ""}
    touch "$out"
''
