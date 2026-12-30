# Input staging and links

By staging I mean taking a file located under the nix store, and symlinking it too a location under `$NIX_BUILD_TOP`.

Nixja, nixja-scan-deps, nixja-task all are called from the same absolute directory.

This is important because it ensures that a command that works in nixja will work in nixja-task.

Staging is done wholly through nixja-task. We provide nixja-task with a set of inputs (which can be directories or files) and it is responsible for placing them in the correct location under `$NIX_BUILD_TOP`.

The rules for doing so are:

* Directories get copied

    `/nix/store/.../src` -> `$NIX_BUILD_TOP/src/`

* Files get copied too (TODO: symlink them)[^1]

    `/nix/store/...src_main.cpp` -> `$NIX_BUILD_TOP/src/main.cpp`

Doing it this way ensures that each directory is still writable.

`nixja-task` is provided with the store path to the file and the relative path.

[^1]: Originally files were symlinked however some compilers follow the symlink to its base path (in this case inside the nix store). This causes a breakage when a relative file is included, and the compiler looks for the relative include in the nix store and it doesn't find it.
