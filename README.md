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

Nixja requires Nix 2.36 or newer. Enable the `nix-command`, `flakes`,
`ca-derivations`, and `dynamic-derivations` experimental features in your
Nix configuration:

```ini
experimental-features = nix-command flakes ca-derivations dynamic-derivations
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

To generate a build graph from inside a content-addressed derivation, give the
builder the `builder-rpc-v0` system feature and run `nixja` normally. The
enclosing derivation must have a name ending in `.drv`. Nixja detects
`NIX_BUILD_TOP` and submits the generated derivation as its `out` output; Nix can then
build that derivation with `builtins.outputOf`. See
[`tests/nested-build.nix`](./tests/nested-build.nix) for a complete example.

## Command limitations

In order to provide a comprehensive enviornment `nixja` parses the programs from the shell commands (with the hopes of obtaining the `inputSrcs`.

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

Nix-Ninja was a major inspiration for this project, so I though it'd be good to summarize the differences between the two:

1) C++ vs Rust
    - This allows nixja to interface with libraries written in C++ such as
        - Clang/LLVM (for clang-scan-deps)
        - Ninja
        - Nix
        - Patchelf
    - Also not saying Nix-Ninja is one, but open source repos built in rust get a bad rep in my mind since they are usually slop coded.

2) Accurate dependency scanning
    - Nixja uses clang-scan-deps to parse the headers from every file.
    - Nix-Ninja uses some kind of regex based solution, which fails to understand the nuances of macros

3) (TODO) Ninja dyndeps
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
