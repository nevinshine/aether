#ifndef AETHER_ELF64_PRIV_H
#define AETHER_ELF64_PRIV_H

#include "aether_elf.h"
#include "loader_context.h"
#include <stdbool.h>

struct elf64_format_priv {
    // Basic elf properties
    Elf64_Ehdr *ehdr;
    Elf64_Phdr *phdr;
    
    // Dynamic section properties
    Elf64_Dyn *dynamic;
    size_t dynamic_count;
    
    // String and symbol tables
    const char *strtab;
    Elf64_Sym *symtab;
    size_t strtab_sz;
    
    // Hash tables
    uint32_t *hash;
    uint32_t *gnu_hash;
    uint32_t gnu_nbuckets;
    uint32_t gnu_symndx;
    uint32_t gnu_maskwords;
    uint32_t gnu_shift2;
    const uint64_t *gnu_bloom;
    const uint32_t *gnu_buckets;
    const uint32_t *gnu_chain;
    
    size_t symtab_count;
    
    // Relocations
    Elf64_Rela *rela;
    size_t rela_count;
    
    Elf64_Rela *jmprel;
    size_t pltrel_count;
    
    // Dependencies
    const char **needed_names;
    size_t needed_count;
    size_t needed_capacity;
    
    // Memory mapping
    void *map_base;
    size_t map_size;
    bool is_pie;
    
    // Initialization
    void (**init_array)(void);
    size_t init_array_sz;
    void (*init_func)(void);
};

#endif
