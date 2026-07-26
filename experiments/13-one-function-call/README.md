# Experiment 13: One Function Call

This experiment traces a single `printf()` call from source code all the way down to execution to understand lazy binding and the Global Offset Table (GOT).

## The Flow of a Lazy Function Call

```mermaid
flowchart TD
    A[main] -->|call printf| B(PLT Entry for printf)
    B -->|jump *GOT_printf| C{GOT Entry}
    C -- First Call --> D(PLT Resolver Setup)
    D --> E(ld.so Resolver)
    E --> F(Find printf in libc)
    F --> G(Patch GOT_printf with true address)
    G --> H(Execute libc printf)
    H --> I[Return to main]
    
    C -- Subsequent Calls --> H
```

## The GDB Challenge

Compile the `examples/hello.c` program. Open it in `gdb` and observe the GOT entry for `printf` **before** the first call, and **after** the first call.
You will see the exact moment lazy binding patches the GOT!
