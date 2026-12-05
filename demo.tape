Output demo.gif

Set Shell "fish"
Set FontSize 16
Set Width 1200
Set Height 700
Set TypingSpeed 50ms
Set PlaybackSpeed 1.0

Type "cd ~/nixja/tests/data/hello"
Enter
Sleep 500ms

Type "meson setup build"
Enter
Sleep 3s

Type "nixja -C build hello"
Enter
Sleep 5s

Type "./result/build/hello"
Enter
Sleep 5s

Type "nvim ./main.cpp"
Enter
Sleep 1s

Type "3j"
Sleep 300ms

Type "fH"
Sleep 300ms

Type "i"
Sleep 300ms

Type "Incremental Compilation "
Sleep 500ms

Escape
Sleep 500ms

Type ":wq"
Enter
Sleep 1s

Type "nixja -C build hello"
Enter
Sleep 5s

Type "./result/build/hello"
Enter
Sleep 5s
