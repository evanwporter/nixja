Output demo.gif

Set Shell "fish"
Set FontSize 16
Set Width 1200
Set Height 700
Set TypingSpeed 50ms
Set PlaybackSpeed 1.0

Type "nix build .#default -L -o result"
Enter
Sleep 5s

Type "./result/bin/main"
Enter
Sleep 5s

Type "nvim ./src/util.c"
Enter
Sleep 1s

Type "3j"
Sleep 300ms

Type "fm"
Sleep 500ms

Type "i"
Sleep 500ms

Type "Incremental Compilation "
Sleep 1s

Escape
Sleep 500ms

Type ":wq"
Enter
Sleep 1s

Type "nix build .#default -L -o result"
Enter
Sleep 5s

Type "./result/bin/main"
Enter
Sleep 5s
