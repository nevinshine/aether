# Instrumentation Architecture

Aether provides deep observability into the runtime linking process without cluttering the core loader logic. The instrumentation subsystem is completely isolated in `src/instrumentation/` and exposes a small API of hook functions used throughout the loader.

## Architecture

```mermaid
graph TD
    A[Guest Executable] --> B(Aether Core Loader)
    B -->|Hooks| C{Instrumentation Subsystem}
    
    C --> D[Trace `trace.c`]
    C --> E[Stats `stats.c`]
    C --> F[Profiler `profile.c`]
    C --> G[Graph Export `graph.c`]
    
    D --> D1[Chrome Trace Event JSON]
    E --> E1[Timeline & Heat Map]
    F --> F1[Relocation Timings]
    G --> G1[Graphviz DOT File]
```

## Trace Generation (`trace.c`)

When `AETHER_TRACE=<path>` is set, Aether emits events in the **Chrome Trace Event Format (JSON)**. This allows the runtime behavior to be visualized in powerful timelines like [Perfetto](https://ui.perfetto.dev/) or `chrome://tracing`.

Aether traces two types of events:
1. **Phases:** Used for bounded operations like `Executable Load`, `Dependency Discovery`, and `Relocations`.
2. **Instants:** Used for point-in-time events like `lazy binding`, `constructor`, or `dlopen` calls.

By dropping the generated JSON file into Perfetto, you can visually explore where the loader spends its time.

## Loader Statistics (`stats.c`)

When `AETHER_STATS=1` is set, Aether captures and aggregates summary statistics that are printed upon termination.
This provides a quick overview without requiring a trace viewer.

**Symbol Heat Map**: The statistics engine includes a small hash table that tracks every symbol lookup and probe. It prints a "Heat Map" of the top 10 most frequently looked-up symbols, allowing researchers to study the efficiency of lazy binding and hash algorithms.

## Relocation Profiling (`profile.c`)

When `AETHER_PROFILE=1` is set, Aether measures exactly how long each individual relocation takes to process, categorized by type (e.g., `JUMP_SLOT`, `GLOB_DAT`, `COPY`, `TPOFF64`).

Instead of merely counting the number of relocations, it records the total and average execution time in microseconds. This allows for fair comparisons between workloads and clearly highlights the performance differences between static (`GLOB_DAT`) and dynamic (`JUMP_SLOT`) resolution.

## Dependency Graph (`graph.c`)

When `AETHER_DUMP_GRAPH=<path>` is set, Aether exports the dependency graph of the loaded process in **Graphviz DOT** format. 

The exported graph is an analysis artifact, decorating nodes with metadata such as:
- Symbol visibility (`LOCAL` vs `GLOBAL`)
- Presence of Thread-Local Storage (`TLS`)
- Number of exported symbols
- Number of relocations

You can render the graph into an image using:
```bash
dot -Tpng deps.dot -o deps.png
```
