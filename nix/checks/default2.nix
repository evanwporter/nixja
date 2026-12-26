# final here is the final package set
{
    self,
    final,
    prev,
}:
{
    test-ninja = import ./ninja.nix final;
    test-nix = import ./nix.nix final;
    test-nixja = import ./nixja.nix final;
    test-clang = import ./clang.nix final;
    noctalia = import ./noctalia.nix final prev;
}
