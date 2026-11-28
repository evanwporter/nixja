# Files

## Terminilogy

`source_root`: The directory nixja is run from. This will become `$NIX_BUILD_TOP`

`build_root`: The directory nixja executes commands from (specified with `-C`)

`build_relative`: `build_root` relative to `source_root`

`project_path`: Path relative to `build_root`; input file or output file.

`store_path`: Absolute nix store path

`command_path`: Path as expressed within a shell command; relative to its execution directory or absolute within the Nix store.

## Classification

Every file can be classified as one of the following:

| File type          | Description                                                                                         | Example                            | Required action                                           |
| ------------------ | --------------------------------------------------------------------------------------------------- | ---------------------------------- | --------------------------------------------------------- |
| Source file        | A pre-existing project file located within `source_root` that is not produced by a Ninja edge.      | `../../src/main.cpp`               | Add to store and stage in builder.                        |
| Generated file     | A file produced by another Ninja build edge, regardless of whether it currently exists on the host. | `main.o`                           | Obtain from producing derivation.                         |
| Nix store file     | A file belonging to an existing Nix store object, such as a compiler, library, or header.           | `/nix/store/abc-gcc/include/foo.h` | Register the containing Nix store object as a dependency. |
| External host file | A file located outside both `source_root` and the Nix store that is not produced by a Ninja edge.   | `/usr/include/foo.h`               | Reject or explicitly import into the Nix store.           |


## Input, Output & Program Paths

Every ninja input and output path can be either absolute or relative to the build directory.

So we must normalize each path relative to `build_root`.

Absolute paths must be checked to see if they are within `source_root`, otherwise Error!

Input files must be checked to see if they exist.

### Program Paths

Program paths can either be absolute, relative or a single word

## Paths Belong as Part of a Command

These paths are scraped from the ninja command. They are only checked for (a) existence and (b) if they are nix store paths

