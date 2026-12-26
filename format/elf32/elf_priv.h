#ifndef AETHER_ELF32_PRIV_H
#define AETHER_ELF32_PRIV_H

#include "aether_elf.h"
#include <stddef.h>

struct elf32_format_priv {
    // String and symbol tables
    const char *strtab;
    Elf32_Sym *symtab;
    size_t strtab_sz;
    
    // Hash tables
    uint32_t *hash;
    
    // GNU Hash table
    uint32_t *gnu_hash;
    uint32_t gnu_nbuckets;
    uint32_t gnu_symndx;
    uint32_t gnu_maskwords;
    uint32_t gnu_shift2;
    const uint32_t *gnu_bloom;
    const uint32_t *gnu_buckets;
    const uint32_t *gnu_chain;
    
    size_t symtab_count;
    
    // Relocations
    Elf32_Rel *rel;
    size_t rel_count;
    
    Elf32_Rel *jmprel;
    size_t pltrel_count;
    
    // Dependencies
    const char **needed_names;
    size_t needed_count;
    size_t needed_capacity;
};

#endif // AETHER_ELF32_PRIV_H
