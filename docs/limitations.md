# Aether Supported Features & Limitations

Aether is an educational linker aiming to demonstrate foundational ELF concepts without mirroring the immense complexity of an enterprise-grade linker like glibc's `ld-linux.so`.

## Supported Features

| Feature | Status |
|---|:---:|
| ELF64 Loading | ✅ |
| Position Independent Executables (PIE) | ✅ |
| `DT_NEEDED` Shared Library loading | ✅ |
| Recursive Dependency Resolution | ✅ |
| Lazy PLT Binding | ✅ |
| Eager Relocations (`RELATIVE`, `COPY`, `GLOB_DAT`) | ✅ |
| Constructors (`INIT_ARRAY`) | ✅ |
| Initial-Exec Static TLS | ✅ |
| General Dynamic TLS & DTV | ✅ |

## Limitations & Missing Features

| Feature | Status | Note |
|---|:---:|---|
| Dynamic Loading (`dlopen()`) | 🚧 | Planned for Stage 8. |
| GNU Hash (`DT_GNU_HASH`) | 🚧 | Currently only parses legacy SYSV hash tables. |
| Symbol Versioning | 🚧 | Versioning nodes are skipped. |
| IFUNCs | 🚧 | Indirect functions (resolver dispatch) are not supported. |
| Destructors (`FINI_ARRAY`) | 🚧 | Planned. |
| RELRO | 🚧 | Read-Only relocations mapping protections are ignored. |
| TLS Descriptors (TLSDESC) | 🚧 | The GNU2 TLS dialect is not yet supported. |
