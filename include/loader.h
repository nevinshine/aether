#ifndef AETHER_LOADER_H
#define AETHER_LOADER_H

#include "aether_elf.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

enum object_state {
    OBJ_MAPPED,
    OBJ_RELOCATED,
    OBJ_INITIALIZING,
    OBJ_INITIALIZED,
    OBJ_PUBLISHED,
    OBJ_UNLOADING,
    OBJ_UNMAPPED,
    OBJ_DESTROYED
};

enum symbol_visibility {
    VIS_LOCAL,
    VIS_GLOBAL
};

struct loaded_object {
    /* Lifecycle */
    enum object_state state;
    enum symbol_visibility visibility;
    
    /* Identity */
    char *name;
    char *soname;
    int refcount;
    
    /* Memory Layout */
    void *map_base;
    size_t map_size;
    uint64_t load_bias;
    uint64_t entry;
    uint64_t phdr_addr;
    
    /* ELF metadata */
    Elf64_Ehdr ehdr;
    Elf64_Phdr *phdrs;
    size_t phnum;
    
    /* RELRO */
    uint64_t relro_start;
    uint64_t relro_size;
    
    /* EH Frame */
    uint64_t eh_frame_start;
    uint64_t eh_frame_size;
    
    /* Dynamic section */
    Elf64_Dyn *dynamic;
    uintptr_t *pltgot;
    
    /* TLS */
    bool has_tls;
    uintptr_t tls_template;
    size_t tls_filesz;
    size_t tls_memsz;
    size_t tls_align;
    size_t tls_offset;
    size_t tls_module_id;
    
    /* Symbol tables */
    Elf64_Sym *symtab;
    const char *strtab;
    
    // SysV Hash
    uint32_t *hash;
    
    // GNU Hash
    uint32_t *gnu_hash;
    uint32_t gnu_nbuckets;
    uint32_t gnu_symndx;
    uint32_t gnu_maskwords;
    uint32_t gnu_shift2;
    const uint64_t *gnu_bloom;
    const uint32_t *gnu_buckets;
    const uint32_t *gnu_chain;

    size_t symtab_count;
    
    /* Constructors */
    uintptr_t init_func;
    uintptr_t *init_array;
    size_t init_array_count;
    
    uintptr_t fini_func;
    uintptr_t *fini_array;
    size_t fini_array_count;

    /* Relocations */
    Elf64_Rela *rela;
    size_t rela_count;
    
    Elf64_Rela *jmprel;
    size_t pltrel_count;
    
    /* Dependency graph */
    struct loaded_object **needed;
    size_t needed_count;
    
};

#define MAX_OBJECTS 128
struct loader_context {
    struct loaded_object *objects[MAX_OBJECTS];
    size_t object_count;
};

extern struct loader_context ctx;

void add_object(struct loaded_object *obj);
struct loaded_object *find_object_by_name(const char *name);
struct loaded_object *load_elf(const char *path);

#endif // AETHER_LOADER_H
