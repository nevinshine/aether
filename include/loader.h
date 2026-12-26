#ifndef AETHER_LOADER_H
#define AETHER_LOADER_H

#include "format_api.h"
#include "loader_context.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef enum {
    OBJ_NEW,
    OBJ_MAPPING,
    OBJ_MAPPED,
    OBJ_DYNAMIC_PARSED,
    OBJ_DEPENDENCIES_LOADED,
    OBJ_TLS_READY,
    OBJ_RELOCATED,
    OBJ_CONSTRUCTED,
    OBJ_ACTIVE,
    OBJ_UNLOADING,
    OBJ_DEAD
} loader_object_state_t;

typedef enum {
    RELOC_NONE,
    RELOC_IN_PROGRESS,
    RELOC_DONE
} reloc_state_t;

typedef enum {
    CTOR_NONE,
    CTOR_RUNNING,
    CTOR_DONE
} ctor_state_t;

typedef enum {
    TLS_NONE,
    TLS_ALLOCATED,
    TLS_INITIALIZED
} tls_state_t;

enum symbol_visibility {
    VIS_LOCAL,
    VIS_GLOBAL
};

typedef enum {
    VISIT_NONE,
    VISIT_DISCOVERING,
    VISIT_DISCOVERED,
    VISIT_SORTED
} graph_visit_state_t;

struct loaded_object {
    /* ---------------------------------
     * Lifecycle & Ownership
     * --------------------------------- */
    loader_object_state_t state;
    
    // Ownership metadata for GC roots
    int external_refcount;
    bool pinned;
    
    struct loaded_object **dependencies;
    size_t dependencies_count;
    
    struct loaded_object **dependents;
    size_t dependents_count;
    
    bool dependency_graph_complete;
    int namespace_id; // Future: symbol isolation
    
    // Graph iteration states
    graph_visit_state_t visit_state;
    uint32_t object_id;
    
    // Detailed states for sub-phases
    reloc_state_t reloc_state;
    ctor_state_t ctor_state;
    tls_state_t tls_state;
    
    /* ---------------------------------
     * Identity
     * --------------------------------- */
    char *name;
    char *soname;
    enum symbol_visibility visibility;

    /* ---------------------------------
     * Memory & Hardware State
     * --------------------------------- */
    loader_context_t *ctx;
    
    /* Memory Layout */
    void *map_base;
    size_t map_size;
    uint64_t load_bias;
    uint64_t entry;
    uint64_t phdr_addr;
    
    /* ELF metadata */
    format_ehdr_t ehdr;
    format_phdr_t phdrs;
    size_t phnum;
    uint16_t phentsize;
    
    /* RELRO */
    uint64_t relro_start;
    uint64_t relro_size;
    
    /* EH Frame */
    uint64_t eh_frame_start;
    uint64_t eh_frame_size;
    
    /* Dynamic section */
    format_dynamic_t dynamic;
    uintptr_t *pltgot;
    
    /* TLS */
    bool has_tls;
    uintptr_t tls_template;
    size_t tls_filesz;
    size_t tls_memsz;
    size_t tls_align;
    size_t tls_offset;
    size_t tls_module_id;
    
    /* Format private state (e.g. symtab, strtab, hashes, relocations) */
    void *format_priv;
    
    /* Constructors */
    uintptr_t init_func;
    uintptr_t *init_array;
    size_t init_array_count;
    
    uintptr_t fini_func;
    uintptr_t *fini_array;
    size_t fini_array_count;
    
    /* Dependency graph */
    struct loaded_object **needed;
    size_t needed_count;
    
};

struct loaded_object *load_elf(loader_context_t *ctx, const char *path);

struct loaded_object *find_object_by_addr(loader_context_t *ctx, uint64_t addr);

void loader_object_transition(struct loaded_object *obj, loader_object_state_t new_state);

int validate_and_sort_graph(loader_graph_t *graph);

#endif // AETHER_LOADER_H
