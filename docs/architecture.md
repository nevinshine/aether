# Architecture

Aether is designed with modularity in mind. It separates concerns between the physical ELF loading and the logical linking processes.

```text
Kernel
   │
   ▼
Aether (main.c)
   │
   ├── ELF Loader (loader.c)
   ├── Dependency Loader (deps.c)
   ├── Symbol Resolver (symbols.c)
   ├── Relocation Engine (relocate.c)
   ├── Constructor Runner (constructors.c)
   └── (future) Lazy Binder
```

## Core Data Structures

The `struct loaded_object` is the heart of Aether, representing a single ELF object in memory:

- **Identity**: `name`, `soname`
- **Memory Layout**: `load_bias`, `entry`, `phdr_addr`
- **ELF Metadata**: headers and dynamic section
- **Symbol Tables**: `symtab`, `strtab`, `hash`
- **Constructors**: `.init`, `.init_array`, etc.
- **Relocations**: `.rela.dyn`, `.rela.plt`
- **Dependency Graph**: an array of pointers to `struct loaded_object` for `DT_NEEDED` libraries.
- **Runtime State**: `OBJ_MAPPED`, `OBJ_RELOCATED`, `OBJ_INITIALIZING`, `OBJ_INITIALIZED`
