# Aether Next (v1.2 / Stage 12)

## Goal

Increase compatibility with real-world Linux binaries while preserving the research instrumentation.

## Status (v1.1 "Research Edition")

- ✓ Custom ELF loader
- ✓ Runtime linker
- ✓ Lazy binding
- ✓ TLS (IE + GD)
- ✓ dlopen/dlsym/dlclose
- ✓ GNU Hash
- ✓ RELRO
- ✓ Basic IFUNC
- ✓ Instrumentation
- ✓ Regression tests
- ✓ Documentation

## Highest Priority (v1.2)

- [ ] ELF Symbol Versioning (`DT_VERSYM`, `DT_VERDEF`, `DT_VERNEED`)
- [ ] `R_X86_64_TLSDESC`
- [ ] Complete IFUNC environment
- [ ] GNU Property Notes
- [ ] Full glibc startup support

## Research Goals

- [ ] Compare Aether vs glibc loader
- [ ] Startup-time benchmarking
- [ ] Symbol lookup benchmarking
- [ ] Relocation visualization improvements

## Validation

Target programs:

- [ ] `/bin/true`
- [ ] `/bin/echo`
- [ ] `/bin/cat`
- [ ] BusyBox
- [ ] Static PIE tests
