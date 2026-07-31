# Aether Architecture

Aether is an educational x86-64 runtime linker and loader. It mimics the behavior of standard dynamic linkers (like `ld-linux.so`) but runs as a standard host executable within a `glibc` process.

## High-Level Execution Flow

Aether executes in several distinct phases when launching a dynamically linked executable:

```text
       ELF
        │
        ▼
 Program Headers
        │
        ▼
  PT_LOAD Mapping
        │
        ▼
 PT_DYNAMIC Parsing
        │
        ▼
  Dependency Graph
        │
        ▼
 Relocation Passes
        │
        ▼
    TLS Setup
        │
        ▼
   Constructors
        │
        ▼
   Entry Point
```

1. **Mapping:** Aether memory-maps the target executable and parses its ELF segments (`PT_LOAD`).
2. **Dependency Resolution:** It reads the `PT_DYNAMIC` segment to discover `DT_NEEDED` dependencies, recursively mapping them into the address space.
3. **Relocation:** After all objects are loaded, it performs 3 relocation passes across the entire object dependency graph.
4. **TLS:** It evaluates `PT_TLS` headers and allocates static Thread Local Storage and the Dynamic Thread Vector (DTV).
5. **Constructors:** It executes `INIT_ARRAY` functions for all loaded objects, in reverse dependency order.
6. **Execution:** Finally, it swaps the thread context (`%fs`) and jumps directly to the entry point of the guest executable.
