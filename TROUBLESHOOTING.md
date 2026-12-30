Nixja is essentially one big hack.

Possible issues:

1) A command fails because a file is missing.

Usually this means that the ninja command in question is failing to specify a input file, and thus its not brought into the closure.

Sometimes the failing command is not the one that needs to be fixed. For example an earlier command that generates files may fail to include said file as an output, thus its not specified as an input for files in the future.

2) Install Path is used during the build phase.

This happens if the install path is used to decide the build output paths. Because building and installing are distinct phases, the install path during the phase will be different than the install path during the install phase.
