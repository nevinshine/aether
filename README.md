# Aether

Aether is a custom, educational x86-64 runtime ELF loader and linker built from scratch. It is designed to demonstrate how an operating system bootstraps dynamically linked executables, resolves dependencies, and manages runtime memory.

## Features (Aether v1.0.0)

| Feature | Status |
|---|:---:|
| ELF64 Loading | ✅ |
| Position Independent Executables (PIE) | ✅ |
| Shared Libraries (`DT_NEEDED`) | ✅ |
| Lazy PLT Binding | ✅ |
| Constructors (`INIT_ARRAY`) | ✅ |
| Initial-Exec TLS | ✅ |
| General Dynamic TLS | ✅ |
| `dlopen()` / `dlsym()` | 🚧 |
| GNU Hash | 🚧 |
| IFUNC | 🚧 |
| Symbol Versioning | 🚧 |

## Documentation

Aether's internal mechanics and design are extensively documented. See the `docs/` folder for detailed guides:
- [Architecture](docs/architecture.md)
- [Internals](docs/internals.md)
- [Loader](docs/loader.md)
- [Relocations](docs/relocations.md)
- [Lazy Binding](docs/lazy-binding.md)
- [Thread Local Storage](docs/tls.md)
- [Limitations](docs/limitations.md)
- [Roadmap](docs/roadmap.md)

## Testing

Aether includes a comprehensive suite of automated regression tests for each major milestone. To run them:

```bash
make clean
make
make test
```
