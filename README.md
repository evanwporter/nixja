# Nixja

Drop in (not really) replacement for ninja.

The primary goal is to combine ninja + nix. Another goal is to keep it simple (see [this article](https://grugbrain.dev/))

If it wasn't obvious this is my WIP take on nix-ninja.

This is good for CI builds where the /nix/store/ is kept between runs.

The major downside, and why its not good for local builds is that every run we need scan every source file for dependencies. This necessary for purity. Luckily scanning is pretty fast (even for large repos).

The hope is to maintain first class support for meson and cmake.

## Rationale

I've never used nix-ninja, but I assume its excellent. I did use the design docs from nix-ninja when designing this.

Unlike nix-ninja, this is built in C++. There are two reasons for this choice:

(1) Idk a lick of rust. I would've (a) had to learn it (not fun) and even then development would be super slow or (b) would've had to use AI to generate it from start to finish (also not fun). There's enough AI slop rust projects out there and I didn't want nixja to be one of those.

(2) Eventually I want to interface directly with llvm (instead of going through `clang-scan-deps`) to parse files and discover dependencies. This looks like static linking against llvm (somehow) and modifying clang-scan-deps directly to fit my projects. Then I'll probably due a hefty strip of all the unused symbols. Idk how this would be done in rust easily.

(3) I <3 C++.

## Usage

(1) Build it

(1.5) Stage all files

(2) Navigate to `example/`

(3) Run `./nixja hello`

(4) Profit

# Release 

TODO: Add tests

## TO THINK ABOUT

Idk what will happen if ninja writes the output files outside of the ./ directory
