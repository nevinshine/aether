# Aether: A Research Runtime

> **Aether is a research-oriented x86-64 ELF runtime linker for Linux that exposes, measures, and visualizes the behavior of runtime linking.**

Our goal is not to chase bug-for-bug glibc compatibility, but rather to define success as:
> *"Aether can execute an increasingly broad set of ELF binaries while providing unparalleled visibility into the runtime linking process."*

Aether strips away the dense optimization hacks of production linkers in favor of explicit, readable state machines and a fully decoupled observability suite.

## What is Aether?

Aether started as an educational loader, but has evolved into a research platform for studying ELF runtime linking. While standard `ld.so` is heavily optimized in Assembly, Aether is written in standard C, explicitly separating core linker subsystems (dependency resolution, relocation, TLS) from performance telemetry and instrumentation.

This makes Aether a powerful tool for operating systems courses, compiler and linker education, runtime systems research, benchmarking symbol lookup algorithms, and experimenting with alternative loader strategies.

## Features

- **ELF Loading**: Parses and maps `PT_LOAD` and `PT_DYNAMIC` segments of x86-64 `PIE` executables and shared libraries.
- **Dependency Graph**: Recursively resolves and loads `DT_NEEDED` dependencies into an isolated runtime namespace.
- **Relocations**: Resolves standard x86-64 relocations (`RELATIVE`, `64`, `GLOB_DAT`, `COPY`).
- **Lazy Binding**: `JUMP_SLOT` relocations are deferred until their first invocation via a lightweight assembly trampoline.
- **Thread-Local Storage**: Supports Initial Exec (IE) and General Dynamic (GD) TLS models, mapping TLS segments and fulfilling `__tls_get_addr`.
- **Dynamic Loading**: Injects `dlopen`, `dlsym`, and `dlclose` into the guest's global namespace, providing full dynamic loading capabilities at runtime.
- **Correct Unloading**: Proper teardown lifecycle with `munmap()` and removal of TLS imagery to prevent resource leaks during `dlclose`.
- **Advanced Features**: Supports GNU Hash (`DT_GNU_HASH`), RELRO (`PT_GNU_RELRO`), simple IFUNC (`STT_GNU_IFUNC`, `R_X86_64_IRELATIVE`), and EH Frame tracking (`PT_GNU_EH_FRAME`).

### Limitations
- **Symbol Versioning**: Full symbol versioning is deferred.
- **IFUNC Limitations**:
  - Supported: ✓ simple IFUNC resolver (static function pointer return). `getauxval(AT_HWCAP)` is passed to resolvers.
  - Not yet supported: ✗ glibc IFUNC ecosystem, ✗ complex resolver environments.

## Architecture

Aether cleanly separates its core linker logic from its instrumentation hooks. 

```mermaid
graph TD
    A[Guest Executable] --> B(Aether Core Loader)
    B -->|Hooks| C{Instrumentation Subsystem}
    
    C --> D[Trace `trace.c`]
    C --> E[Stats `stats.c`]
    C --> F[Profiler `profile.c`]
    C --> G[Graph Export `graph.c`]
```

## Research Instrumentation

Aether provides deep visibility into the loading process. These outputs are enabled via environment variables:

- `AETHER_TRACE=<path.json>`: Generates a Chrome Trace Event JSON file visualizing the loader's timeline (compatible with Perfetto).
- `AETHER_STATS=1`: Prints symbol lookup statistics, phase timings, and a symbol heat map at exit.
- `AETHER_PROFILE=1`: Provides granular microsecond-level timing of individual relocation types (e.g. `JUMP_SLOT` vs `GLOB_DAT`).
- `AETHER_DUMP_GRAPH=<path.dot>`: Exports the dependency graph of the loaded process, enriched with metadata about TLS, exports, and relocations.

## Quick Start

1. Compile Aether and the included examples:
   ```bash
   make
   ```
2. Run an example binary under Aether:
   ```bash
   ./aether examples/aether-dyn
   ```
3. Run with full instrumentation enabled:
   ```bash
   AETHER_STATS=1 AETHER_PROFILE=1 AETHER_TRACE=trace.json AETHER_DUMP_GRAPH=deps.dot ./aether examples/aether-dyn
   ```

## Examples

We provide three canonical examples for generating trace datasets, located in the `docs/examples/` directory:

1. **Minimal `hello_world`**: The smallest possible dynamically linked executable, providing a clean trace and no external library dependencies.
2. **Aether Demo `aether-dyn`**: A showcase program exercising lazy binding, TLS resolution, and relocations against `libA.so` and `libB.so`.
3. **Real-world Executable `true`**: A custom, `libc`-free replica of `/bin/true` to showcase how Aether runs a classic Unix utility.

## Repository Layout

```text
aether/
├── docs/                      # Architectural docs & principles
│   ├── examples/              # Canonical traces, stats, and graphs
│   ├── instrumentation_architecture.md
│   └── design_principles.md
├── src/                       # Core Loader
│   ├── main.c                 # Entry point & setup
│   ├── loader.c               # ELF parsing & mapping
│   ├── deps.c                 # Dependency graph resolution
│   ├── symbols.c              # Symbol lookup & hashing
│   ├── relocate.c             # Relocation engine
│   ├── tls.c                  # Thread-Local Storage management
│   ├── dlfcn.c                # dlopen, dlsym, dlclose APIs
│   ├── trampoline.s           # Lazy binding ASM trampoline
│   └── instrumentation/       # Observability suite
│       ├── trace.c            # Chrome Trace Event generation
│       ├── stats.c            # Phase timing & symbol heatmap
│       ├── profile.c          # Relocation micro-benchmarks
│       └── graph.c            # Graphviz DOT export
├── include/                   # Headers
├── examples/                  # Example binaries
└── tests/                     # Integration tests
```

## Future Work

Aether remains under active development. The immediate next milestones revolve around **Stage 12: ELF ABI Compatibility**, which will introduce support for standard `glibc` libraries by implementing Symbol Versioning, remaining relocation types, and GNU property notes, to fully close the ABI gaps.

Future instrumentation goals include Session IDs to group test artifacts and Symbol Resolution Replay functionality.
