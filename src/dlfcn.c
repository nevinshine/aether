#include "debug.h"
#include "aether.h"
#include "tls.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include "instrumentation/instrumentation.h"

#define RTLD_GLOBAL 0x100

void *aether_dlopen(const char *filename, int flags) {
    set_host_fs();
    loader_lock();
    trace_instant("dlopen", filename);
    
    // 1. find_loaded
    struct loaded_object *obj = find_object_by_name(filename);
    if (obj) {
        obj->refcount++;
        aether_log(DBG_DLFCN, "dlopen: %s already loaded, refcount=%d", filename, obj->refcount);
        loader_unlock();
        set_guest_fs();
        return obj;
    }
    
    // 2. load_elf
    aether_log(DBG_DLFCN, "dlopen: Loading new object: %s", filename);
    trace_begin("Executable Load");
    obj = load_elf(filename);
    trace_end("Executable Load");
    if (!obj) {
        aether_log(DBG_DLFCN, "dlopen: Failed to load %s", filename);
        loader_unlock();
        set_guest_fs();
        return NULL;
    }
    
    obj->visibility = (flags & RTLD_GLOBAL) ? VIS_GLOBAL : VIS_LOCAL;
    
    // 3. load_dependencies
    trace_begin("Dependency Discovery");
    load_dependencies(obj);
    trace_end("Dependency Discovery");
    
    // 4. assign TLS
    trace_begin("TLS");
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *o = ctx.objects[i];
        if (o->has_tls && o->tls_module_id == 0) {
            aether_register_tls_module(o);
        }
    }
    trace_end("TLS");
    
    // 5. relocate
    trace_begin("Relocations");
    for (size_t i = 0; i < ctx.object_count; i++) {
        if (ctx.objects[i]->state < OBJ_RELOCATED) {
            relocate_object(ctx.objects[i]);
        }
    }
    trace_end("Relocations");
    
    // 6. constructors
    trace_begin("Constructors");
    initialize_object(obj);
    trace_end("Constructors");
    
    // 7. publish
    for (size_t i = 0; i < ctx.object_count; i++) {
        if (ctx.objects[i]->state == OBJ_INITIALIZED) {
            ctx.objects[i]->state = OBJ_PUBLISHED;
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
        struct symbol_match match = lookup_symbol(symbol, NULL);
        loader_unlock();
        set_guest_fs();
        return (void *)match.address;
    }
    
    if (!symbol) return NULL;
    
    set_host_fs();
    loader_lock();
    
    struct loaded_object *obj = (struct loaded_object *)handle;
    struct symbol_match match = dlsym_lookup(obj, symbol);
    
    loader_unlock();
    set_guest_fs();
    
    return (void *)match.address;
}

extern void remove_object(struct loaded_object *obj);
extern void aether_unregister_tls_module(struct loaded_object *obj);

static void decrement_refcount(struct loaded_object *obj) {
    if (!obj) return;
    if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_DESTROYED || obj->state == OBJ_UNLOADING) return;
    
    if (obj->refcount > 0) {
        obj->refcount--;
    }
    
    if (obj->refcount == 0) {
        obj->state = OBJ_UNLOADING;
        
        // Execute destructors (reverse order for FINI_ARRAY)
        if (obj->fini_array) {
            for (size_t i = obj->fini_array_count; i > 0; i--) {
                void (*fini)(void) = (void (*)(void))(obj->fini_array[i-1]);
                set_guest_fs();
                fini();
                set_host_fs();
            }
        }
        if (obj->fini_func) {
            void (*fini)(void) = (void (*)(void))(obj->fini_func);
            set_guest_fs();
            fini();
            set_host_fs();
        }
        
        obj->state = OBJ_UNMAPPED;
        aether_unregister_tls_module(obj);
        
        if (obj->map_base) {
            munmap(obj->map_base, obj->map_size);
        }
        
        remove_object(obj);
        obj->state = OBJ_DESTROYED;
        
        // Decrement dependencies
        for (size_t i = 0; i < obj->needed_count; i++) {
            decrement_refcount(obj->needed[i]);
        }
        
        if (obj->name) free(obj->name);
        if (obj->soname) free(obj->soname);
        if (obj->needed) free(obj->needed);
        free(obj);
    }
}

int aether_dlclose(void *handle) {
    if (!handle) return -1;
    set_host_fs();
    loader_lock();
    
    struct loaded_object *obj = (struct loaded_object *)handle;
    
    int valid = 0;
    for (size_t i = 0; i < ctx.object_count; i++) {
        if (ctx.objects[i] == obj) {
            valid = 1;
            break;
        }
    }
    
    if (valid) {
        trace_instant("dlclose", obj->name);
        decrement_refcount(obj);
    } else {
        fprintf(stderr, "aether_dlclose: invalid handle %p", handle);
    }
    
    loader_unlock();
    set_guest_fs();
    return valid ? 0 : -1;
}
