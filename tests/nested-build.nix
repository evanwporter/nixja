{
	pkgs,
	fixture,
	target,
	expected,
}:
pkgs.runCommand "nixja-nested-${fixture}" {
	requiredSystemFeatures = ["recursive-nix"];
	nativeBuildInputs = [pkgs.nixja pkgs.cmake pkgs.ninja pkgs.llvmPackages_22.clang];
	src = ./data + "/${fixture}";
} ''
  cp -r "$src" source
  chmod -R u+w source
  cd source
  cmake -S . -B build -G Ninja
  nixja -C build ${target}
  printf '%s\n' ${pkgs.lib.escapeShellArg expected} > expected
  ./result/build/${target} > actual
  cmp expected actual
  touch "$out"
''
