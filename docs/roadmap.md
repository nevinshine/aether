# Roadmap: Stage 8

The next primary target for `Aether` is implementing dynamic runtime loading (`dlopen()`). This capability fundamentally alters the architecture because objects can be loaded—and destroyed—arbitrarily long after the initial executable has entered `main()`.

To manage this complexity, Stage 8 is broken down into four incremental sub-stages.

## Stage 8A: Dynamic Loading
The core `dlopen()` system. We will allow the guest to dynamically ask Aether to map a new shared object.
- Parse `dlopen()` arguments.
- Map the library and its unique dependencies.
- Perform relocations on the newly loaded objects.
- Expand the Dynamic Thread Vector (DTV) for new TLS allocations.
- Execute constructors (`INIT_ARRAY`).

*Note: Unloading will not be supported in this sub-stage.*

## Stage 8B: Runtime Symbol Lookup
Implement `dlsym()`.
- Export Aether's `dlsym` intercept.
- Traverse the loaded dependency graph or search a specific object's symbol table based on the provided handle.

## Stage 8C: Handle Management & Reference Counting
When `dlopen()` is called multiple times for the same library, the library must not be loaded twice.
- Implement reference counters inside `struct loaded_object`.
- Return abstract handles rather than raw internal pointers.

## Stage 8D: Unloading (`dlclose()`)
The final, and most dangerous, piece of dynamic loading.
- Decrement reference counts upon `dlclose()`.
- If a count reaches zero, execute destructors (`FINI_ARRAY`).
- Safely `munmap()` the object memory.
- Unload orphaned dependencies recursively.
