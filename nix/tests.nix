{ lib, ... }:
{
    perSystem =
        { pkgs, ... }:
        let
            examples = {
                kati = {
                    executable = "main";
                    expected = "Hello from Kati!";
                };
                hello = {
                    expected = "Hello dynamic derivations!";
                };
                embed = {
                    expected = "Hello embedded data!";
                };
                header = {
                    expected = "Hello header example!";
                };
                multi-source = {
                    expected = "Hello multi-source example!";
                };
                shared-lib = {
                    expected = "Hello shared-lib example!";
                };
                run-script = {
                    expected = "Hello run-script example!";
                };
                cd-script = {
                    expected = "Hello cd-script example!";
                };
                dynamic-deps = {
                    expected = "Hello dynamic-deps example!";
                };
                generated-header = {
                    expected = "Hello generated header example!";
                };
                generated-tool = {
                    expected = "Hello generated tool!";
                };
                fmt-lib = {
                    expected = "hello world there";
                };
                fmt-pch = {
                    expected = "hello pch world there";
                };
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
            checks =
                lib.mapAttrs' (
                    name: example:
                    let
                        built = (builtins.getAttr "example-${name}" pkgs).target;
                        executable = example.executable or "build/main";
                    in
                    lib.nameValuePair "example-${name}" (
                        pkgs.runCommand "nixja-example-${name}-check" { inherit built; } ''
                            "$built/${executable}" > actual
                            printf '%s\n' ${lib.escapeShellArg example.expected} > expected
                            cmp expected actual
                            ${example.extraCheck or ""}
                            touch "$out"
                        ''
                    )
                ) examples
                // {
                    example-symlink-alias =
                        pkgs.runCommand "nixja-symlink-alias-check"
                            {
                                built = pkgs.example-symlink-alias.target;
                            }
                            ''
                                printf 'symlink alias preserved\n' > expected
                                cmp expected "$built/result.txt"
                                touch "$out"
                            '';
                    example-static-source =
                        pkgs.runCommand "nixja-static-source-check"
                            {
                                built = pkgs.example-static-source.target;
                            }
                            ''
                                printf 'declared\nhidden\n' > expected
                                cmp expected "$built/full.txt"
                                touch "$out"
                            '';
                    example-static-explicit-inputs =
                        pkgs.runCommand "nixja-static-explicit-inputs-check"
                            {
                                built = pkgs.example-static-explicit-inputs.target;
                            }
                            ''
                                printf 'declared\n' > expected
                                cmp expected "$built/explicit.txt"
                                touch "$out"
                            '';
                    test-clang =
                        pkgs.runCommand "nixja-test-clang-check"
                            {
                                built = pkgs.test-clang.target;
                            }
                            ''
                                "$built/build/bin/clang" --version > actual
                                grep -F 'clang version ${pkgs.llvmPackages_22.clang-unwrapped.version}' actual
                                touch "$out"
                            '';
                    test-ninja =
                        pkgs.runCommand "nixja-test-ninja-check"
                            {
                                built = pkgs.test-ninja.target;
                            }
                            ''
                                "$built/build/ninja" --version > actual
                                printf '%s\n' ${lib.escapeShellArg pkgs.ninja.version} > expected
                                cmp expected actual
                                touch "$out"
                            '';
                    # TODO: Abstract this
                    test-nixja =
                        pkgs.runCommand "nixja-self-build-check"
                            {
                                built = pkgs.test-nixja.target;
                            }
                            ''
                                "$built/build/src/nixja/nixja" --help > help
                                grep -F 'A Ninja compatible build system for Nix.' help
                                touch "$out"
                            '';
                    test-nix =
                        pkgs.runCommand "nixja-test-nix-check"
                            {
                                built = pkgs.test-nix.target;
                            }
                            ''
                                "$built/src/nix/build/nix" --version > actual
                                printf '%s\n' ${lib.escapeShellArg "nix (Nix) ${pkgs.nix.version}"} > expected
                                cmp expected actual
                                touch "$out"
                            '';
                    test-systemd =
                        pkgs.runCommand "nixja-test-systemd-check"
                            {
                                built = pkgs.test-systemd.target;
                            }
                            ''
                                "$built/build/systemd" --version > actual
                                grep -F ${lib.escapeShellArg "systemd ${pkgs.systemd.version}"} actual
                                touch "$out"
                            '';
                    test-noctalia =
                        pkgs.runCommand "nixja-test-noctalia-check"
                            {
                                built = pkgs.test-noctalia.target;
                            }
                            ''
                                "$built/build/noctalia" --version > actual
                                grep -F ${lib.escapeShellArg pkgs.noctalia.version} actual
                                touch "$out"
                            '';
                    test-tmux =
                        pkgs.runCommand "nixja-test-tmux-check"
                            {
                                built = pkgs.test-tmux.target;
                            }
                            ''
                                "$built/tmux" -V > actual
                                printf '%s\n' ${lib.escapeShellArg "tmux ${pkgs.tmux.version}"} > expected
                                cmp expected actual
                                touch "$out"
                            '';
                };
        };
}
