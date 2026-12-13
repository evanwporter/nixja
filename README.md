<div align="center">

# Nixja

Drop in (not really) replacement for ninja in 1.7k LOC.

But the hope is to maintain first class support for Ninja files generated with Meson and CMake while also being very simple and maintainable.

![](./demo.gif)

</div>

<!-- ## Use Cases -->
<!---->
<!-- Bringing incremental builds with Nix to the cloud. -->
<!---->
<!-- This is good for CI builds where the /nix/store/ is kept between runs. -->
<!---->
<!-- The major downside, and why its not good for local builds is that every run we need scan every source file for dependencies. This necessary for purity. Luckily scanning is pretty fast (even for large repos). -->
<!---->
<!-- The hope is to maintain first class support for meson and cmake. -->

## Getting Started

Nixja requires Nix 2.36 or newer. Enable the `ca-derivations` and `dynamic-derivations` experimental features in your Nix configuration:

```ini
experimental-features = ca-derivations dynamic-derivations
extra-system-features = builder-rpc-v0
```

Getting started is as simple as doing:

```shell
$ nix run github:evanwporter/nixja -- -h
```

For example to build this repo we can do

```shell
$ cmake -S . -B build -GNinja
$ nix run github:evanwporter/nixja -- -C build nixja
```

## Command limitations

In order to provide a comprehensive enviornment `nixja` parses the programs from the shell commands with the hopes of obtaining the `inputSrcs`.

Not all shell commands can be parsed. For example enviornment variables won't get parsed.

So if you get a program not found error then you can fix it by adding the program to the enviornment variable list `$NIXJA_SRCS`. This will get passed on too every generated derivations inputSrcs.

```nix
{
    stdenv,
    programA,
    programB
}: stdenv.mkDerivation {
    ...

    NIXJA_SRCS = [
        programA
        programB
    ];

    ...
}
```

## Importance

Well incremental compilation is something that nix lacks. In particular incremental compilation in the cloud. The hope is that this project brings it up to date with projects like Bazel and Buck2.

## Nixja vs Nix-Ninja

Nix-Ninja was a major inspiration for this project, so I thought it'd be good to summarize the differences between the two:

1) C++ vs Rust
    - Nixja is written in C++ while Nix-Ninja is written in Rust
    - C++ allows nixja to interface with libraries such as
        - Clang/LLVM (for clang-scan-deps)
        - Ninja
        - Nix
        - Patchelf
    - Also not saying Nix-Ninja is one, but open source repos built in rust get a bad rep in my mind since they are usually slop coded.

2) Accurate dependency scanning
    - Nixja uses clang-scan-deps to parse the headers from every file.
    - Nix-Ninja uses some kind of regex based solution, which fails to understand the nuances of macros

3) Dynamic Dependencies
    - Read this first: https://github.com/pdtpartners/nix-ninja/blob/main/docs/dynamic-deps.md
    - Nixja and Nix-Ninja handle this in different ways
        - Nixja uses a seperate nixja and nixja-scan-deps program.
        - Idk how Nix-Ninja handles it

4) (TODO) Ninja dyndeps
    - Nix-Ninja is built on N2 which doesn't support dyndeps
    - Nixja is built on Ninja which does support dyndeps
        - This means Nixja will eventually be able too support modules




<!-- # Release  -->
<!---->
<!-- TODO: Add tests -->
<!---->
<!-- ## TO THINK ABOUT -->
<!---->
<!-- Idk what will happen if ninja writes the output files outside of the ./ directory -->

## Nix builders and examples

The default overlay provides `mkMesonPackage` and `mkCMakePackage` for
projects that generate Ninja files. Each returns a derivation that emits a
Nix derivation; its `target` attribute refers to the dynamically built result.
For example, with the experimental features and `builder-rpc-v0` enabled as
above, build the imported Meson hello example with:

```shell
nix build .#example-hello
./result/build/hello
```

The flake checks include CMake and Meson fixture builds and, on Linux, NixOS
VM tests for the imported examples. Dynamic derivation checks require a Nix
builder that supports `builder-rpc-v0`.
