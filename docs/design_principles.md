# Aether Design Principles

Aether was built with a set of core principles that guide its development and architectural decisions. These principles ensure the project remains accessible as a teaching tool while retaining the robustness required for a research platform.

## 1. Educational Clarity over Maximum Optimization
Aether prioritizes readable, straightforward C code. While production linkers (like `ld.so`) employ extensive hand-written assembly, complex data structures, and dense optimization hacks to shave off microseconds, Aether prefers standard C loops, clear variable names, and explicit logic. We optimize only where it does not obscure the underlying mechanics of runtime linking.

## 2. Modular Implementation
The loader is strictly compartmentalized. Symbol resolution (`symbols.c`), dependency loading (`deps.c`), relocations (`relocate.c`), and Thread-Local Storage (`tls.c`) are cleanly separated. This allows students and researchers to study or modify one specific subsystem without needing to understand the entirety of the linker.

## 3. Explicit State Machines
Aether models the lifecycle of loaded objects explicitly rather than implicitly. Every object transitions through well-defined states: `LOADED -> RELOCATED -> INITIALIZED`. When implementing unloading and destruction, we do not simply call `free(obj)`; we step through `UNLOADING -> FINI_ARRAY -> UNMAPPED -> DESTROYED`. This prevents subtle use-after-free bugs and makes the linker's behavior deterministic and easy to trace.

## 4. Instrumentation Isolated from Loader Logic
As a research platform, observing the loader is critical. However, embedding `printf`s and timer hooks directly inside relocation loops or symbol lookups ruins educational clarity. Aether's observability suite is strictly isolated in `src/instrumentation/`. The core loader only invokes minimal, macro-like hook functions (e.g., `trace_begin()`, `stats_record_lookup()`). This guarantees that studying the ELF format is not hindered by telemetry noise.

## 5. Incremental Implementation Strategy
Aether was built, and continues to evolve, incrementally. Each stage of development introduces exactly one new major capability (e.g., Lazy Binding, then Thread-Local Storage, then dynamic loading with `dlopen`). This prevents feature creep and ensures every subsystem is robust before layering on additional complexity.
