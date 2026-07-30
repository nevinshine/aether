# Aether

An educational x86-64 ELF runtime linker written in C.

## Current Status

Implemented:

- [x] ELF64 loader
- [x] PIE support
- [x] PT_DYNAMIC parsing
- [x] Dependency loading (DT_NEEDED)
- [x] R_X86_64_RELATIVE
- [x] R_X86_64_64
- [x] R_X86_64_COPY
- [x] R_X86_64_GLOB_DAT
- [x] R_X86_64_JUMP_SLOT (eager)
- [x] DT_INIT / DT_INIT_ARRAY

Planned:

- [ ] Lazy PLT binding
- [ ] TLS
- [ ] IFUNC
- [ ] Symbol Versioning

## Building

```bash
make
```

## Running Example

```bash
./aether examples/aether-dyn
```
