#include "debug.h"
#include "aether.h"
#include "platform_api.h"
#include "loader_string.h"
#include "loader_mem.h"
#include "loader_format.h"
#include "loader_format.h"
#include "tls.h"
#include "instrumentation/instrumentation.h"

typedef union dtv {
    size_t counter;
    void *pointer;
} dtv_t;

struct tcb {
    struct tcb *tcb;
    dtv_t *dtv;
};

static uint64_t orig_fs = 0;
static uint64_t guest_fs = 0;

void set_guest_fs(void) {
    if (guest_fs) host_set_tls_base((void *)guest_fs);
}

void set_host_fs(void) {
    if (orig_fs) host_set_tls_base((void *)orig_fs);
}

static inline size_t align_up(size_t val, size_t align) {
    if (align == 0) return val;
    return (val + align - 1) & ~(align - 1);
}

static size_t current_dtv_capacity = 0;
static size_t next_module_id = 1;

#define MAX_MODULES 1024
static bool module_id_freelist[MAX_MODULES] = {false};

static size_t allocate_module_id(void) {
    for (size_t i = 1; i < next_module_id && i < MAX_MODULES; i++) {
        if (module_id_freelist[i]) {
            module_id_freelist[i] = false;
            return i;
        }
    }
    if (next_module_id < MAX_MODULES) {
        return next_module_id++;
    }
    loader_fprintf(HOST_STDERR, "Aether: out of TLS module IDs\n");
    return 0;
}

static void free_module_id(size_t id) {
    if (id > 0 && id < MAX_MODULES) {
        module_id_freelist[id] = true;
    }
}

void allocate_tls_block(struct loaded_object **objects, size_t count) {
    size_t total_offset = 0;
    
    // 1. Compute TLS layout
    for (size_t i = 0; i < count; i++) {
        struct loaded_object *obj = objects[i];
        if (!obj->has_tls) continue;
        
        obj->tls_module_id = allocate_module_id();

        // Variant II TLS layout (x86-64): 
        // TLS block is placed *before* the thread pointer.
        total_offset = align_up(total_offset + obj->tls_memsz, obj->tls_align);
        obj->tls_offset = total_offset;
        
        aether_log(DBG_TLS, "Layout %s module_id=%zu size=0x%zx align=0x%zx offset=0x%zx", 
               obj->name, obj->tls_module_id, obj->tls_memsz, obj->tls_align, obj->tls_offset);
    }

    if (total_offset == 0) {
        // Even if no TLS, we need a basic TCB for %fs:0 to work
        total_offset = 16; 
    }

    size_t dtv_offset = total_offset + sizeof(struct tcb);
    current_dtv_capacity = next_module_id + 4; // Add some padding for future dlopens
    size_t dtv_size = sizeof(dtv_t) * current_dtv_capacity;
    size_t alloc_size = align_up(dtv_offset + dtv_size, 16);
    void *tls_block = host_memory_map(NULL, alloc_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    
    if (tls_block == (void*)-1) {
        loader_printf("host_memory_map for TLS failed");
        host_exit(1);
    }

    struct tcb *tcb_ptr = (struct tcb *)((char *)tls_block + total_offset);
    dtv_t *dtv = (dtv_t *)((char *)tls_block + dtv_offset);

    // 3. Build TCB and DTV header
    tcb_ptr->tcb = tcb_ptr; // fs:0 must point to itself
    tcb_ptr->dtv = dtv;
    dtv[0].counter = 1; // Generation 1

    // 4. Copy .tdata and zero .tbss, populate DTV
    for (size_t i = 0; i < count; i++) {
        struct loaded_object *obj = objects[i];
        if (!obj->has_tls) continue;

        void *dest = (char *)tcb_ptr - obj->tls_offset;
        dtv[obj->tls_module_id].pointer = dest;

        loader_memcpy(dest, (void *)obj->tls_template, obj->tls_filesz);
        loader_memset((char *)dest + obj->tls_filesz, 0, obj->tls_memsz - obj->tls_filesz);
        
        obj->tls_state = TLS_INITIALIZED;
        loader_object_transition(obj, OBJ_TLS_READY);
    }

    // Save the host's fs and store the guest's fs for later
    void *orig_fs_ptr = NULL;
    host_get_tls_base(&orig_fs_ptr);
    orig_fs = (uint64_t)orig_fs_ptr;
    guest_fs = (unsigned long)tcb_ptr;
    
    aether_log(DBG_TLS, "Allocated block=%p dtv=%p", tcb_ptr, dtv);
}

intptr_t tls_symbol_offset(struct loaded_object *obj, const loader_sym_t *sym) {
    // The symbol's offset relative to the thread pointer (%fs)
    return (intptr_t)sym->value - (intptr_t)obj->tls_offset;
}

void *tls_module_base(size_t module_id) {
    struct tcb *tcb_ptr;
#ifdef AETHER_ARCH_I386
    asm("mov %%gs:0, %0" : "=r"(tcb_ptr));
#else
    asm("mov %%fs:0, %0" : "=r"(tcb_ptr));
#endif
    return tcb_ptr->dtv[module_id].pointer;
}

void *aether_tls_get_addr(tls_index *ti) {
    void *base = tls_module_base(ti->ti_module);
    void *addr = (char *)base + ti->ti_offset;
    return addr;
}

void aether_register_tls_module(loader_context_t *ctx, struct loaded_object *obj) {
    if (!obj->has_tls) return;
    
    obj->tls_module_id = allocate_module_id();
    obj->tls_state = TLS_ALLOCATED;
    
    struct tcb *tcb;
#ifdef AETHER_ARCH_I386
    __asm__ volatile("mov %%gs:0, %0" : "=r"(tcb));
#else
    __asm__ volatile("mov %%fs:0, %0" : "=r"(tcb));
#endif
    
    if (next_module_id > current_dtv_capacity) {
        size_t new_capacity = current_dtv_capacity * 2;
        dtv_t *new_dtv = loader_perm_alloc(ctx, ALLOC_TLS, sizeof(dtv_t) * new_capacity);
        loader_memset(new_dtv, 0, sizeof(dtv_t) * new_capacity);
        loader_memcpy(new_dtv, tcb->dtv, sizeof(dtv_t) * current_dtv_capacity);
        
        tcb->dtv = new_dtv;
        current_dtv_capacity = new_capacity;
    }
    
    void *mod_tls = loader_perm_alloc(ctx, ALLOC_TLS, obj->tls_memsz);
    loader_memcpy(mod_tls, (void *)obj->tls_template, obj->tls_filesz);
    loader_memset((char *)mod_tls + obj->tls_filesz, 0, obj->tls_memsz - obj->tls_filesz);
    
    tcb->dtv[obj->tls_module_id].pointer = mod_tls;
    aether_log(DBG_TLS, "Expanded DTV for %s (module %zu)", obj->name, obj->tls_module_id);
    obj->tls_state = TLS_INITIALIZED;
    loader_object_transition(obj, OBJ_TLS_READY);
    trace_instant(ctx, "tls_module", "register");
}

void aether_unregister_tls_module(loader_context_t *ctx, struct loaded_object *obj) {
    if (!obj->has_tls) return;
    if (obj->tls_module_id == 0) return;
    
    struct tcb *tcb;
#ifdef AETHER_ARCH_I386
    __asm__ volatile("mov %%gs:0, %0" : "=r"(tcb));
#else
    __asm__ volatile("mov %%fs:0, %0" : "=r"(tcb));
#endif
    
    void *mod_tls = tcb->dtv[obj->tls_module_id].pointer;
    if (mod_tls) {
        /* free(mod_tls); */
        tcb->dtv[obj->tls_module_id].pointer = NULL;
    }
    
    free_module_id(obj->tls_module_id);
    obj->tls_module_id = 0;
    trace_instant(ctx, "tls_module", "unregister");
}
