# Files

## Terminilogy

`source_root`: The directory nixja is run from. This will become `$NIX_BUILD_TOP`

`build_root`: The directory nixja executes commands from (specified with `-C`)

`build_relative`: `build_root` relative to `source_root`

`project_path`: An input or output path under `source_root`, expressed relative to `build_root`, or an absolute path in the Nix store.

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

Every Ninja input and output path can be either absolute or relative to the build directory.

Normalize paths under `source_root` relative to `build_root`. Keep Nix store paths absolute and register their containing store objects as dependencies; they do not need to be staged in the project tree.

Reject paths outside both `source_root` and the Nix store. Outputs must be inside `build_root`.

Source and Nix store inputs must exist. Generated inputs are identified by their producing Ninja edge and need not exist until that edge has been built.

### Program Paths

Program paths can either be absolute, relative or a single word

## Paths Belong as Part of a Command

These paths are scraped from the ninja command. They are only checked for (a) existence and (b) if they are nix store paths


# Take 2

The `project_path` is either a nix store path or a path under `source_root`. There are two types: input and output. If a output path leads to the nix store then we raise error.

The `command_path` is a path that appears in the shell command but is effectively invisible to ninja. They can either be a path under `source_root` or a nix store path. input paths are checked for their existence. outputs paths are not.&#x20;

OPERATIONS: We need to make sure that absolute paths (not in nix store) are under `source_root` and are then converted to relative paths (relative to build_root). Command paths and input paths located in the nix store are added to the input.srcs (or at least seperated)

Am I missing anything


| Function                    | Normalizes | Checks existence | Checks location            | Imports |
| --------------------------- | ---------- | ---------------- | -------------------------- | ------- |
| `normalize_path()`          | Yes        | No               | Lexical                    | No      |
| `validate_input_path()`     | No         | Yes              | Physical                   | No      |
| `validate_output_path()`    | No         | No               | Physical, where resolvable | No      |
| `add_dependency_to_store()` | No         | Yes              | Yes                        | Yes     |


For static edge processing:

The logic is simply:
- Normalize every input.
- If it has no producer, check its existence.
- If it is a Nix store path, register it.
- If it is a local file, import and stage it.
- If it has a producer, treat it as a generated output.
