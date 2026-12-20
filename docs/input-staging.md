# Input staging and links

Nixja, nixja-scan-deps, nixja-task all are called from the same absolute directory.

This is important because it ensures that a command that works in nixja will work in nixja-task.
