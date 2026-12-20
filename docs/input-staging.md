# Input staging and links

By staging I mean taking a file located under the nix store, and symlinking it too a location under `$NIX_BUILD_TOP`.

Nixja, nixja-scan-deps, nixja-task all are called from the same absolute directory.

This is important because it ensures that a command that works in nixja will work in nixja-task.

```
  $NIX_BUILD_TOP/              # commonly /build in a Nix sandbox
  └── DIR/                     # reconstructed source root
      ├── src/                 # real, writable directory
      │   └── main.cpp -> /nix/store/.../src/main.cpp
      └── build/               # real, writable build directory
          └── generated.h -> /nix/store/.../build/generated.h

```

Staging is done wholly through nixja-task. We provide nixja-task with a set of inputs (which can be directories or files) and it is responsible for placing them in the correct location under `$NIX_BUILD_TOP`.

The rules for doing so are:

* Directories get copied

    `/nix/store/.../src` -> `$NIX_BUILD_TOP/src/`

* Files get symlinked

    `/nix/store/.../src/main.cpp` -> `$NIX_BUILD_TOP/src/main.cpp`

Doing it this way ensures that each directory is still writable.
