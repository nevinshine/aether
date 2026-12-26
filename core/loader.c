#include "debug.h"
#include "aether.h"
#include <stddef.h>
#include "platform_api.h"
#include "loader_string.h"
#include "loader_mem.h"
#include "loader_format.h"

void loader_object_transition(struct loaded_object *obj, loader_object_state_t new_state) {
    int valid = 0;
    switch (obj->state) {
        case OBJ_NEW:
            if (new_state == OBJ_MAPPING || new_state == OBJ_MAPPED) valid = 1;
            break;
        case OBJ_MAPPING:
            if (new_state == OBJ_MAPPED) valid = 1;
            break;
        case OBJ_MAPPED:
            if (new_state == OBJ_DYNAMIC_PARSED) valid = 1;
            break;
        case OBJ_DYNAMIC_PARSED:
            if (new_state == OBJ_DEPENDENCIES_LOADED) valid = 1;
            break;
        case OBJ_DEPENDENCIES_LOADED:
            if (new_state == OBJ_TLS_READY || new_state == OBJ_RELOCATED) valid = 1;
            break;
        case OBJ_TLS_READY:
            if (new_state == OBJ_RELOCATED) valid = 1;
            break;
        case OBJ_RELOCATED:
            if (new_state == OBJ_CONSTRUCTED) valid = 1;
            break;
        case OBJ_CONSTRUCTED:
            if (new_state == OBJ_ACTIVE) valid = 1;
            break;
        case OBJ_ACTIVE:
            if (new_state == OBJ_UNLOADING) valid = 1;
            break;
        case OBJ_UNLOADING:
            if (new_state == OBJ_DEAD) valid = 1;
            break;
        case OBJ_DEAD:
            break;
    }

    if (!valid && new_state != OBJ_NEW) {
        aether_log(DBG_LOAD, "[WARN] Illegal backward or invalid transition %d -> %d on %s", 
                   obj->state, new_state, obj->name ? obj->name : "unknown");
        return;
    }
    
    aether_log(DBG_LOAD, "Object %s transitioning %d -> %d", obj->name ? obj->name : "unknown", obj->state, new_state);
    obj->state = new_state;
}

static uint32_t next_object_id = 1;

void loader_graph_init(loader_graph_t *graph) {
    loader_memset(graph, 0, sizeof(*graph));
    graph->state = GRAPH_EMPTY;
}

void loader_graph_add_object(loader_graph_t *graph, struct loaded_object *obj) {
    if (graph->object_count < MAX_OBJECTS) {
        obj->object_id = next_object_id++;
        graph->objects[graph->object_count++] = obj;
        graph->generation++;
    }
}

void loader_graph_remove_object(loader_graph_t *graph, struct loaded_object *obj) {
    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i] == obj) {
            graph->objects[i] = graph->objects[graph->object_count - 1];
            graph->object_count--;
            graph->generation++;
            break;
        }
    }
}

struct loaded_object *loader_graph_lookup(loader_graph_t *graph, const char *name) {
    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i]->state == OBJ_NEW || graph->objects[i]->state == OBJ_DEAD || graph->objects[i]->state == OBJ_UNLOADING) continue;
        if (graph->objects[i]->soname && loader_strcmp(graph->objects[i]->soname, name) == 0) return graph->objects[i];
        if (graph->objects[i]->name && loader_strcmp(graph->objects[i]->name, name) == 0) return graph->objects[i];
    }
    return NULL;
}

void loader_graph_add_dependency(loader_graph_t *graph, struct loaded_object *obj, struct loaded_object *dep) {
    (void)graph;
    // We assume dependencies/dependents are allocated dynamically or are large enough.
    // For simplicity, we allocate a small array if it's NULL, or we can just realloc it.
    // Let's use loader_perm_alloc to grow it, or just allocate MAX_OBJECTS for them to avoid realloc for now.
    if (!obj->dependencies) {
        obj->dependencies = loader_perm_alloc(obj->ctx, ALLOC_OBJECT, MAX_OBJECTS * sizeof(struct loaded_object *));
    }
    if (!dep->dependents) {
        dep->dependents = loader_perm_alloc(dep->ctx, ALLOC_OBJECT, MAX_OBJECTS * sizeof(struct loaded_object *));
    }
    
    // Check if it's already a dependency to avoid duplicates (shouldn't happen with our logic, but just in case)
    for (size_t i = 0; i < obj->dependencies_count; i++) {
        if (obj->dependencies[i] == dep) return;
    }
    
    obj->dependencies[obj->dependencies_count++] = dep;
    dep->dependents[dep->dependents_count++] = obj;
}

void loader_graph_finalize(loader_graph_t *graph) {
    graph->state = GRAPH_READY;
}

void loader_graph_fail(loader_graph_t *graph) {
    graph->state = GRAPH_FAILED;
    // Mark remaining objects as UNLOADING
    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i]->state < OBJ_ACTIVE && graph->objects[i]->state > OBJ_NEW) {
            loader_object_transition(graph->objects[i], OBJ_UNLOADING);
        }
    }
    // Reverse topological destruction
    for (int i = (int)graph->topological_count - 1; i >= 0; i--) {
        struct loaded_object *obj = graph->topological_order[i];
        if (obj->state == OBJ_UNLOADING) {
            loader_object_transition(obj, OBJ_DEAD);
            if (obj->map_base && obj->map_size > 0) {
                host_memory_unmap(obj->map_base, obj->map_size);
            }
        }
    }
}

static void gc_mark_dfs(struct loaded_object *obj, bool *gc_marks, loader_graph_t *graph) {
    size_t idx = (size_t)-1;
    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i] == obj) {
            idx = i;
            break;
        }
    }
    
    if (idx == (size_t)-1 || gc_marks[idx]) return;
    
    gc_marks[idx] = true;
    for (size_t i = 0; i < obj->dependencies_count; i++) {
        gc_mark_dfs(obj->dependencies[i], gc_marks, graph);
    }
}

extern void aether_unregister_tls_module(loader_context_t *ctx, struct loaded_object *obj);

void loader_graph_gc(loader_graph_t *graph) {
    graph->generation++;
    graph->state = GRAPH_MUTATING;
    
    bool gc_marks[MAX_OBJECTS];
    loader_memset(gc_marks, 0, sizeof(gc_marks));
    
    // 1. Mark Phase
    for (size_t i = 0; i < graph->object_count; i++) {
        struct loaded_object *obj = graph->objects[i];
        if (obj->external_refcount > 0 || obj->pinned || obj->visibility == VIS_GLOBAL) {
            gc_mark_dfs(obj, gc_marks, graph);
        }
    }
    
    // 2. Sweep Phase - identify dead objects
    bool dead_objects_exist = false;
    for (size_t i = 0; i < graph->object_count; i++) {
        if (!gc_marks[i]) {
            struct loaded_object *obj = graph->objects[i];
            if (obj->state >= OBJ_NEW && obj->state <= OBJ_ACTIVE) {
                loader_object_transition(obj, OBJ_UNLOADING);
                dead_objects_exist = true;
            }
        }
    }
    
    if (!dead_objects_exist) {
        graph->state = GRAPH_READY;
        return;
    }
    
    // 3. Phased Reverse Unloading (Destructors)
    for (int i = (int)graph->topological_count - 1; i >= 0; i--) {
        struct loaded_object *obj = graph->topological_order[i];
        if (obj->state == OBJ_UNLOADING) {
            aether_log(DBG_LOAD, "GC: Unloading %s", obj->name);
            
            // Run destructors
            if (obj->fini_func) {
                void (*fini)(void) = (void (*)(void))obj->fini_func;
                fini();
            }
            for (int j = (int)obj->fini_array_count - 1; j >= 0; j--) {
                void (*fini_ptr)(void) = (void (*)(void))obj->fini_array[j];
                fini_ptr();
            }
            
            if (obj->has_tls && obj->tls_module_id != 0) {
                aether_unregister_tls_module(obj->ctx, obj);
            }
            
            if (obj->map_base && obj->map_size > 0) {
                host_memory_unmap(obj->map_base, obj->map_size);
            }
            
            loader_object_transition(obj, OBJ_DEAD);
        }
    }
    
    // 4. Remove all dead objects and compact
    size_t write_idx = 0;
    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i]->state != OBJ_DEAD) {
            graph->objects[write_idx++] = graph->objects[i];
        }
    }
    graph->object_count = write_idx;
    
    // 5. Rebuild topology
    graph->state = GRAPH_DISCOVERED;
    validate_and_sort_graph(graph);
}

static bool topological_sort_dfs(loader_graph_t *graph, struct loaded_object *obj) {
    if (obj->visit_state == VISIT_SORTED) return true;
    if (obj->visit_state == VISIT_DISCOVERING) {
        aether_log(DBG_LOAD, "[FATAL] Circular dependency detected involving %s. This breaks deterministic constructor ordering.", obj->name ? obj->name : "unknown");
        return false;
    }

    obj->visit_state = VISIT_DISCOVERING;

    for (size_t i = 0; i < obj->dependencies_count; i++) {
        if (!topological_sort_dfs(graph, obj->dependencies[i])) {
            return false;
        }
    }

    obj->visit_state = VISIT_SORTED;
    
    if (graph->topological_count < MAX_OBJECTS) {
        graph->topological_order[graph->topological_count++] = obj;
    }
    
    return true;
}

int validate_and_sort_graph(loader_graph_t *graph) {
    if (graph->state != GRAPH_DISCOVERED) return -1;
    graph->state = GRAPH_VALIDATED;

    graph->topological_count = 0;

    for (size_t i = 0; i < graph->object_count; i++) {
        graph->objects[i]->visit_state = VISIT_NONE;
    }

    for (size_t i = 0; i < graph->object_count; i++) {
        if (graph->objects[i]->visit_state == VISIT_NONE) {
            if (!topological_sort_dfs(graph, graph->objects[i])) {
                loader_graph_fail(graph);
                return -1;
            }
        }
    }
    
    loader_graph_finalize(graph);
    return 0;
}

void loader_graph_verify(loader_graph_t *graph) {
    if (graph->state != GRAPH_READY) return; // Only verify fully built graphs
    
    // Check no mapping/unloading objects
    for (size_t i = 0; i < graph->object_count; i++) {
        struct loaded_object *obj = graph->objects[i];
        if (obj->state == OBJ_MAPPING || obj->state == OBJ_UNLOADING) {
            aether_log(DBG_LOAD, "[FATAL] Graph verify failed: Object %s in invalid state %d", obj->name, obj->state);
            host_exit(1);
        }
    }
    
    // Check symmetric dependencies
    for (size_t i = 0; i < graph->object_count; i++) {
        struct loaded_object *obj = graph->objects[i];
        for (size_t d = 0; d < obj->dependencies_count; d++) {
            struct loaded_object *dep = obj->dependencies[d];
            bool found = false;
            for (size_t dp = 0; dp < dep->dependents_count; dp++) {
                if (dep->dependents[dp] == obj) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                aether_log(DBG_LOAD, "[FATAL] Graph verify failed: Asymmetric dependency %s -> %s", obj->name, dep->name);
                host_exit(1);
            }
        }
    }
    
    // Check for duplicates in objects array
    for (size_t i = 0; i < graph->object_count; i++) {
        for (size_t j = i + 1; j < graph->object_count; j++) {
            if (graph->objects[i] == graph->objects[j]) {
                aether_log(DBG_LOAD, "[FATAL] Graph verify failed: Duplicate object in objects array");
                host_exit(1);
            }
        }
    }
    
    // Check for duplicates in topological_order
    for (size_t i = 0; i < graph->topological_count; i++) {
        for (size_t j = i + 1; j < graph->topological_count; j++) {
            if (graph->topological_order[i] == graph->topological_order[j]) {
                aether_log(DBG_LOAD, "[FATAL] Graph verify failed: Duplicate object in topological array");
                host_exit(1);
            }
        }
    }
}


struct loaded_object* load_elf(loader_context_t *ctx, const char *path) {
    struct loaded_object *existing = loader_graph_lookup(&ctx->graph, path);
    if (existing) return existing;

    struct loaded_object *result = loader_perm_alloc(ctx, ALLOC_OBJECT, sizeof(struct loaded_object));
    loader_memset(result, 0, sizeof(*result));
    result->ctx = ctx;
    result->external_refcount = 1;
    result->name = loader_strdup(ctx, path);
    result->state = OBJ_NEW;
    
    loader_graph_add_object(&ctx->graph, result);

    if (format_map_object(ctx, result, path) != 0) {
        loader_graph_remove_object(&ctx->graph, result);
        return NULL;
    }

    loader_object_transition(result, OBJ_MAPPED);
    aether_log(DBG_LOAD, "Mapped %s (bias: 0x%lx)", result->name, result->load_bias);

    if (result->dynamic) {
        if (format_parse_dynamic(ctx, result) != 0) {
            loader_graph_remove_object(&ctx->graph, result);
            return NULL;
        }
        loader_object_transition(result, OBJ_DYNAMIC_PARSED);
    }
    
    extern void aether_dl_runtime_resolve_trampoline(void);
    if (result->pltgot) {
        result->pltgot[1] = (uintptr_t)result;
        result->pltgot[2] = (uintptr_t)aether_dl_runtime_resolve_trampoline;
    }

    return result;
}

// Aether is currently single-threaded, but we define a critical section
// for loader operations to prepare for future multi-threading support.
void loader_lock(void) {
    // Acquire mutex (no-op for now)
}

void loader_unlock(void) {
    // Release mutex (no-op for now)
}
