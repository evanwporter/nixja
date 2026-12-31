{ ... }:
{
    perSystem = { pkgs, ... }: {
        checks =
            pkgs.lib.mapAttrs'
                # function to apply to each (key, value) pair in the attrset
                (
                    name: _: pkgs.lib.nameValuePair (pkgs.lib.removeSuffix ".nix" name) (import ./programs/${name} pkgs)
                )
                # attrset
                (
                    # filter out directories
                    pkgs.lib.filterAttrs
                        # lambda function that accepts a attra key, value pair
                        # and returns true if the value is "directory"
                        (name: type: type == "regular" && pkgs.lib.hasSuffix ".nix" name)
                        (builtins.readDir ./programs)
                )
            // import ./examples pkgs;
    };
}
