#include "debug.h"
#include "aether.h"
#include "platform_api.h"
#include "loader_format.h"
#include "tls.h"
#include "instrumentation/instrumentation.h"


static loader_context_t *local_dl_ctx = NULL;

void aether_dlfcn_init(loader_context_t *ctx) {
    /* 
     * This exists ONLY because POSIX fixes the function signatures of dlopen/dlsym.
     * It is the ONLY permitted hidden context in the loader.
     * No other subsystem may introduce a similar global!
     */
    local_dl_ctx = ctx;
}
void *aether_dlopen(const char *filename, int flags) {
    set_host_fs();
    loader_lock();
    trace_instant(local_dl_ctx, "dlopen", filename);
    
    // 1. find_loaded
    struct loaded_object *obj = loader_graph_lookup(&local_dl_ctx->graph, filename);
    if (obj) {
        obj->external_refcount++;
        aether_log(DBG_DLFCN, "dlopen: %s already loaded, external_refcount=%d", filename, obj->external_refcount);
        loader_unlock();
        set_guest_fs();
        return obj;
    }
    
    // 2. load_elf
    aether_log(DBG_DLFCN, "dlopen: Loading new object: %s", filename);
    trace_begin(local_dl_ctx, "Executable Load");
    obj = load_elf(local_dl_ctx, filename);
    trace_end(local_dl_ctx, "Executable Load");
    if (!obj) {
        aether_log(DBG_DLFCN, "dlopen: Failed to load %s", filename);
        loader_unlock();
        set_guest_fs();
        return NULL;
    }
    
    obj->visibility = (flags & RTLD_GLOBAL) ? VIS_GLOBAL : VIS_LOCAL;
    
    // 3. load_dependencies
    trace_begin(local_dl_ctx, "Dependency Discovery");
    load_dependencies(local_dl_ctx, obj);
    trace_end(local_dl_ctx, "Dependency Discovery");
    
    if (validate_and_sort_graph(&local_dl_ctx->graph) != 0) {
        loader_fprintf(HOST_STDERR, "dlopen: graph validation failed\n");
        loader_unlock();
        set_guest_fs();
        return NULL;
    }
    
    // 4. assign TLS
    trace_begin(local_dl_ctx, "TLS");
    for (size_t i = 0; i < local_dl_ctx->graph.object_count; i++) {
        struct loaded_object *o = local_dl_ctx->graph.objects[i];
        if (o->has_tls && o->tls_module_id == 0) {
            aether_register_tls_module(local_dl_ctx, o);
        }
    }
    trace_end(local_dl_ctx, "TLS");
    
    // 5. relocate
    trace_begin(local_dl_ctx, "Relocations");
    for (size_t i = 0; i < local_dl_ctx->graph.topological_count; i++) {
        if (local_dl_ctx->graph.topological_order[i]->state < OBJ_RELOCATED) {
            relocate_object(local_dl_ctx, local_dl_ctx->graph.topological_order[i]);
        }
    }
    trace_end(local_dl_ctx, "Relocations");
    
    // 6. constructors
    trace_begin(local_dl_ctx, "Constructors");
    for (size_t i = 0; i < local_dl_ctx->graph.topological_count; i++) {
        if (local_dl_ctx->graph.topological_order[i]->state < OBJ_CONSTRUCTED) {
            initialize_object(local_dl_ctx, local_dl_ctx->graph.topological_order[i]);
        }
    }
    trace_end(local_dl_ctx, "Constructors");
    
    // 7. publish
    for (size_t i = 0; i < local_dl_ctx->graph.object_count; i++) {
        if (local_dl_ctx->graph.objects[i]->state == OBJ_CONSTRUCTED) {
            aether_assert(local_dl_ctx->graph.objects[i]->ctor_state == CTOR_DONE);
            loader_object_transition(local_dl_ctx->graph.objects[i], OBJ_ACTIVE);
        }
    }
    
    loader_unlock();
    set_guest_fs();
    return obj;
}

void *aether_dlsym(void *handle, const char *symbol) {
    if (!handle) { // RTLD_DEFAULT
        set_host_fs();
        loader_lock();
        struct symbol_match match = lookup_symbol(local_dl_ctx, symbol, NULL);
        loader_unlock();
        set_guest_fs();
        return (void *)match.address;
    }
    
    if (!symbol) return NULL;
    
    set_host_fs();
    loader_lock();
    
    struct loaded_object *obj = (struct loaded_object *)handle;
    
    // Validate handle exists in the graph to prevent stale handle usage
    int valid = 0;
    for (size_t i = 0; i < local_dl_ctx->graph.object_count; i++) {
        if (local_dl_ctx->graph.objects[i] == obj) {
            valid = 1;
            break;
        }
    }
    
    struct symbol_match match = {0};
    if (valid) {
        match = dlsym_lookup(local_dl_ctx, obj, symbol);
    } else {
        loader_fprintf(HOST_STDERR, "aether_dlsym: stale handle %p\n", handle);
    }
    
    loader_unlock();
    set_guest_fs();
    
    return (void *)match.address;
}

extern void aether_unregister_tls_module(loader_context_t *ctx, struct loaded_object *obj);

static void decrement_refcount(loader_context_t *ctx, struct loaded_object *obj) {
    if (!obj) return;
    if (obj->state >= OBJ_UNLOADING) return;
    
    if (obj->external_refcount > 0) {
        obj->external_refcount--;
    }
    
    if (obj->external_refcount == 0) {
        aether_log(DBG_DLFCN, "dlclose: %s external_refcount reached 0, triggering GC", obj->name);
        loader_graph_gc(&ctx->graph);
    }
}

int aether_dlclose(void *handle) {
    if (!handle) return -1;
    set_host_fs();
    loader_lock();
    
    struct loaded_object *obj = (struct loaded_object *)handle;
    
    int valid = 0;
    for (size_t i = 0; i < local_dl_ctx->graph.object_count; i++) {
        if (local_dl_ctx->graph.objects[i] == obj) {
            valid = 1;
            break;
        }
    }
    
    if (valid) {
        trace_instant(local_dl_ctx, "dlclose", obj->name);
        decrement_refcount(local_dl_ctx, obj);
    } else {
        loader_fprintf(HOST_STDERR, "aether_dlclose: invalid handle %p", handle);
    }
    
    loader_unlock();
    set_guest_fs();
    return valid ? 0 : -1;
}

void aether_verify_graph(void) {
    if (local_dl_ctx) {
        loader_graph_verify(&local_dl_ctx->graph);
    }
}
