# Aether Internals

Aether's internal architecture is designed around several core C structures and logic passes.

## `loader_context`
The global state is maintained in `struct loader_context ctx;`. It holds an array of all mapped `loaded_object` pointers in the exact order they were discovered.

## `loaded_object`
This is the heart of Aether. For every executable and shared library mapped into memory, a `loaded_object` is allocated. It stores:
- **Paths & Names:** `path`, `name`.
- **Memory Mapping:** `load_bias`, boundaries, and pointers to the parsed ELF Header and Program Headers.
- **Dynamic State:** Pointers to `symtab`, `strtab`, `hash`, `rela`, and `pltrel`.
- **TLS Metadata:** `tls_memsz`, `tls_offset`, and `tls_module_id`.

## Dependency Graph
When an object is loaded, its `PT_DYNAMIC` segment is scanned for `DT_NEEDED` entries. These represent shared library dependencies (like `libA.so`). `Aether` resolves the dependency path relative to the object's `$ORIGIN` or the executable directory, and synchronously loads it. This creates a breadth-first flat array of objects stored in `ctx.objects`.

## Symbol Lookup Flow
When a relocation requests a symbol by name, Aether resolves it via `lookup_symbol()`:
1. **Internal Intercept:** It checks `lookup_internal_symbol()` to intercept runtime helper functions (like `__tls_get_addr`).
2. **Global Search:** It iterates sequentially through all loaded objects in `ctx.objects`.
3. **Hash Lookup:** For each object, it uses the SYSV hash table to quickly determine if the object exports the requested symbol.
4. **Visibility Checks:** It ignores `SHN_UNDEF` and `STV_HIDDEN` symbols.

## Relocation Passes
To satisfy intricate dependencies (e.g., `COPY` relocations needing the actual address before others are resolved), relocations execute in three distinct passes across all objects:
1. **Pass 1:** `R_X86_64_RELATIVE` (Fixing up internal absolute pointers based on PIE load bias).
2. **Pass 2:** `R_X86_64_COPY` (Copying data from shared libraries into the executable's `.bss`).
3. **Pass 3:** Standard Binding (`GLOB_DAT`, `JUMP_SLOT`, `64`, `TPOFF64`, `DTPMOD64`, `DTPOFF64`).
