#include "aether.h"
#include "loader_string.h"
#include "tls.h"
#include "instrumentation/instrumentation.h"

static struct loaded_object internal_obj = { .name = "[aether-internal]" };

static struct symbol_match lookup_internal_symbol(const char *name) {
    struct symbol_match match = {0};
    if (loader_strcmp(name, "__tls_get_addr") == 0) {
        match.obj = &internal_obj;
        match.address = (uintptr_t)&aether_tls_get_addr;
        match.found = 1;
    } else if (loader_strcmp(name, "dlopen") == 0) {
        match.obj = &internal_obj;
        match.address = (uintptr_t)&aether_dlopen;
        match.found = 1;
    } else if (loader_strcmp(name, "dlsym") == 0) {
        match.obj = &internal_obj;
        match.address = (uintptr_t)&aether_dlsym;
        match.found = 1;
    } else if (loader_strcmp(name, "dlclose") == 0) {
        match.obj = &internal_obj;
        match.address = (uintptr_t)&aether_dlclose;
        match.found = 1;
    } else if (loader_strcmp(name, "__aether_verify_graph") == 0) {
        match.obj = &internal_obj;
        // Since loader_graph_verify takes graph, we need a wrapper
        // Wait, a wrapper is better in dlfcn.c. Let's just expose the wrapper.
        extern void aether_verify_graph(void);
        match.address = (uintptr_t)&aether_verify_graph;
        match.found = 1;
    }
    return match;
}

static uint32_t sysv_hash(const char *name) {
    uint32_t h = 0, g;
    while (*name) {
        h = (h << 4) + *name++;
        if ((g = h & 0xf0000000)) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

static uint32_t aether_gnu_hash(const char *name) {
    uint32_t h = 5381;
    for (unsigned char c = *name; c != '\0'; c = *++name)
        h = h * 33 + c;
    return h;
}

static struct symbol_match lookup_symbol_in_object(loader_context_t *ctx, struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, size_t *probes, int require_default) {
    struct symbol_match match = {0};
    (void)ctx; // used by stats_record_gnu_hash in format layer
    
    if (format_lookup_symbol(obj, name, sysv_h, gnu_h, &match.sym, probes, require_default) == 0) {
        match.obj = obj;
        match.address = obj->load_bias + match.sym.value;
        match.found = 1;
    }
    return match;
}

struct symbol_match lookup_symbol_skip(loader_context_t *ctx, const char *name, struct loaded_object *req_obj, struct loaded_object *skip_obj) {
    uint64_t t_start = stats_get_time_ns();
    size_t probes = 0;

    struct symbol_match match = lookup_internal_symbol(name);
    if (match.found) {
        stats_record_lookup(ctx, 1, 0, stats_get_time_ns() - t_start, name);
        return match;
    }

    uint32_t sysv_h = sysv_hash(name);
    uint32_t gnu_h = aether_gnu_hash(name);

    // BFS discovery order via graph->objects
    for (size_t i = 0; i < ctx->graph.object_count; i++) {
        struct loaded_object *obj = ctx->graph.objects[i];
        if (obj == skip_obj) continue;
        if (obj->state == OBJ_NEW || obj->state == OBJ_DEAD || obj->state == OBJ_UNLOADING) continue;
        
        // Check namespace
        if (req_obj && obj->namespace_id != req_obj->namespace_id) continue;
        
        if (obj->visibility != VIS_GLOBAL && obj != req_obj) {
            if (req_obj == NULL) {
                continue;
            }
        }

        match = lookup_symbol_in_object(ctx, obj, name, sysv_h, gnu_h, &probes, 0);
        if (match.found) {
            stats_record_lookup(ctx, 1, probes, stats_get_time_ns() - t_start, name);
            return match;
        }
    }
    
    stats_record_lookup(ctx, 0, probes, stats_get_time_ns() - t_start, name);
    return match;
}

struct symbol_match lookup_symbol(loader_context_t *ctx, const char *name, struct loaded_object *req_obj) {
    return lookup_symbol_skip(ctx, name, req_obj, NULL);
}

// DFS lookup for dlsym
static struct symbol_match dlsym_dfs(loader_context_t *ctx, struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, struct loaded_object **visited, size_t *visited_count, size_t *probes) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == obj) return match;
    }
    if (obj->state == OBJ_NEW || obj->state == OBJ_DEAD || obj->state == OBJ_UNLOADING) return match;
    
    visited[(*visited_count)++] = obj;
    
    // Check this object
    match = lookup_symbol_in_object(ctx, obj, name, sysv_h, gnu_h, probes, 1);
    if (match.found) return match;
    
    // Check dependencies
    for (size_t i = 0; i < obj->needed_count; i++) {
        match = dlsym_dfs(ctx, obj->needed[i], name, sysv_h, gnu_h, visited, visited_count, probes);
        if (match.found) return match;
    }
    
    return match;
}

struct symbol_match dlsym_lookup(loader_context_t *ctx, struct loaded_object *start_obj, const char *name) {
    uint64_t t_start = stats_get_time_ns();
    size_t probes = 0;
    struct loaded_object *visited[MAX_OBJECTS];
    size_t visited_count = 0;
    
    uint32_t sysv_h = sysv_hash(name);
    uint32_t gnu_h = aether_gnu_hash(name);
    
    struct symbol_match match = dlsym_dfs(ctx, start_obj, name, sysv_h, gnu_h, visited, &visited_count, &probes);
    
    if (match.found) {
        stats_record_lookup(ctx, 1, probes, stats_get_time_ns() - t_start, name);
    } else {
        stats_record_lookup(ctx, 0, probes, stats_get_time_ns() - t_start, name);
    }
    
    return match;
}
