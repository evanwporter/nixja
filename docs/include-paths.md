# Include Paths

For compilation commands all include paths (ie: `-i` and `-I`) are created in the compilation edge derivation even it would be empty. 

This is because some compilers issue a warning if any include directories are missing. These warnings can then be escalated to errors.
