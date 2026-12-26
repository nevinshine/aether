#ifndef AETHER_LOADER_CONTEXT_H
#define AETHER_LOADER_CONTEXT_H

#include <stddef.h>
#include <stdint.h>
#include "loader_arena.h"
#include "boot.h"
#include "instrumentation/stats.h"
#include "instrumentation/trace.h"
#include "instrumentation/profile.h"

#define MAX_OBJECTS 128

struct loaded_object;

typedef struct {
    loader_boot_info_t boot;
    loader_stats_t stats;
    loader_trace_t trace;
    loader_profile_t profile;
    uint64_t startup_time_ns;
    uint64_t shutdown_time_ns;
} loader_runtime_t;

typedef enum {
    GRAPH_EMPTY,
    GRAPH_DISCOVERING,
    GRAPH_DISCOVERED,
    GRAPH_VALIDATED,
    GRAPH_SORTED,
    GRAPH_MUTATING,
    GRAPH_READY,
    GRAPH_FAILED
} loader_graph_state_t;

typedef struct loader_graph {
    int namespace_id;
    loader_graph_state_t state;
    struct loaded_object *root;
    
    // Flat storage of all objects in this graph (BFS order)
    struct loaded_object *objects[MAX_OBJECTS];
    size_t object_count;
    
    // Topologically sorted order for relocation/constructors
    struct loaded_object *topological_order[MAX_OBJECTS];
    size_t topological_count;
    // Generation counter for cache invalidation / stale handles
    uint64_t generation;
} loader_graph_t;

typedef struct loader_context {
    /* Runtime state */
    loader_runtime_t runtime;

    /* Memory arenas */
    loader_arena_t permanent;   /* lives for loader lifetime       */
    loader_arena_t scratch;     /* reset between pipeline stages   */

    /* Object graph */
    loader_graph_t graph;
} loader_context_t;

/* Graph APIs */
void loader_graph_init(loader_graph_t *graph);
void loader_graph_add_object(loader_graph_t *graph, struct loaded_object *obj);
void loader_graph_add_dependency(loader_graph_t *graph, struct loaded_object *obj, struct loaded_object *dep);
struct loaded_object *loader_graph_lookup(loader_graph_t *graph, const char *name);
void loader_graph_finalize(loader_graph_t *graph);
void loader_graph_remove_object(loader_graph_t *graph, struct loaded_object *obj);
void loader_graph_gc(loader_graph_t *graph);
void loader_graph_fail(loader_graph_t *graph);
void loader_graph_verify(loader_graph_t *graph);


/* Context lifecycle */
void loader_context_init(loader_context_t *ctx);
void loader_context_print_stats(loader_context_t *ctx);
void loader_context_destroy(loader_context_t *ctx);

#endif /* AETHER_LOADER_CONTEXT_H */
