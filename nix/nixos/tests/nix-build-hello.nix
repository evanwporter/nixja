{ self, pkgs, lib, ... }@args:

import ./nix-build.nix {
  flakeOutput = "example-hello";
  inputsFrom = [ pkgs.example-hello ];
  cmdline = "build/hello";
  expectedStdout = "Hello dynamic derivations!";
} args
