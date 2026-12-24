final:
final.mkKatiDerivation {
    name = "test-tmux";
    inherit (final.tmux)
        src
        buildInputs
        nativeBuildInputs
        configureFlags
        ;
    target = "tmux";
    preKati = ''
        ./configure --prefix=/nonexistent ${final.lib.escapeShellArgs final.tmux.configureFlags}
    '';
}
