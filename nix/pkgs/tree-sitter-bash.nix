{ pkgs }:
pkgs.stdenv.mkDerivation {
    inherit (pkgs.tree-sitter.grammars.tree-sitter-bash) version src;
    pname = "tree-sitter-bash";
    makeFlags = [ "PREFIX=$(out)" ];
}
