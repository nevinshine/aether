#include "aether.h"
#include "tls.h"
#include <string.h>
#include <stdio.h>
#include "instrumentation/instrumentation.h"

static struct loaded_object internal_obj = { .name = "[aether-internal]" };
static Elf64_Sym internal_sym = {0};

static struct symbol_match lookup_internal_symbol(const char *name) {
    struct symbol_match match = {0};
    if (strcmp(name, "__tls_get_addr") == 0) {
        match.obj = &internal_obj;
        match.sym = &internal_sym;
        match.address = (uintptr_t)&aether_tls_get_addr;
    } else if (strcmp(name, "dlopen") == 0) {
        match.obj = &internal_obj;
        match.sym = &internal_sym;
        match.address = (uintptr_t)&aether_dlopen;
    } else if (strcmp(name, "dlsym") == 0) {
        match.obj = &internal_obj;
        match.sym = &internal_sym;
        match.address = (uintptr_t)&aether_dlsym;
    } else if (strcmp(name, "dlclose") == 0) {
        match.obj = &internal_obj;
        match.sym = &internal_sym;
        match.address = (uintptr_t)&aether_dlclose;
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

static struct symbol_match lookup_symbol_in_object(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, size_t *probes, int require_default) {
    struct symbol_match match = {0};
    if (!obj->symtab || !obj->strtab) return match;

    if (obj->gnu_hash) {
        // GNU Hash lookup
        if (obj->gnu_nbuckets == 0) return match;
        
        uint32_t bucket = gnu_h % obj->gnu_nbuckets;
        
        // Bloom filter check
        uint32_t word_idx = (gnu_h / 64) % obj->gnu_maskwords;
        uint64_t mask = (1ULL << (gnu_h % 64)) | (1ULL << ((gnu_h >> obj->gnu_shift2) % 64));
        uint64_t word = obj->gnu_bloom[word_idx];
        if ((word & mask) != mask) {
            if (probes) (*probes)++; // Count bloom filter fail as 1 probe
            stats_record_gnu_hash(1, 0);
            return match;
        }
        
        uint32_t symidx = obj->gnu_buckets[bucket];
        if (symidx == 0) {
            stats_record_gnu_hash(0, 0);
            return match; // Empty bucket
        }
        
        const uint32_t *hasharr = &obj->gnu_chain[symidx - obj->gnu_symndx];
        
        uint32_t hash_val;
        size_t bucket_probes = 0;
        do {
            if (probes) (*probes)++;
            bucket_probes++;
            hash_val = *hasharr++;
            if ((hash_val | 1) == (gnu_h | 1)) {
                Elf64_Sym *sym = &obj->symtab[symidx];
                if (sym->st_shndx != SHN_UNDEF) {
                    if (!require_default || ELF64_ST_VISIBILITY(sym->st_other) == STV_DEFAULT) {
                        if (require_default && (ELF64_ST_BIND(sym->st_info) != STB_GLOBAL && ELF64_ST_BIND(sym->st_info) != STB_WEAK)) {
                            // dlsym constraint
                        } else {
                            const char *sym_name = obj->strtab + sym->st_name;
                            if (strcmp(sym_name, name) == 0) {
                                match.obj = obj;
                                match.sym = sym;
                                match.address = obj->load_bias + sym->st_value;
                                stats_record_gnu_hash(0, bucket_probes);
                                return match;
                            }
                        }
                    }
                }
            }
            symidx++;
        } while ((hash_val & 1) == 0);
        stats_record_gnu_hash(0, bucket_probes);
        
    } else if (obj->hash) {
        // SysV Hash lookup
        uint32_t nbuckets = obj->hash[0];
        uint32_t *buckets = &obj->hash[2];
        uint32_t *chains = &buckets[nbuckets];
        
        if (nbuckets == 0) return match;
        
        for (uint32_t i = buckets[sysv_h % nbuckets]; i != 0; i = chains[i]) {
            if (probes) (*probes)++;
            Elf64_Sym *sym = &obj->symtab[i];
            if (sym->st_shndx == SHN_UNDEF) continue;
            
            if (require_default && ELF64_ST_VISIBILITY(sym->st_other) != STV_DEFAULT) continue;
            if (require_default && ELF64_ST_BIND(sym->st_info) != STB_GLOBAL && ELF64_ST_BIND(sym->st_info) != STB_WEAK) continue;
            if (!require_default && ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
            const char *sym_name = obj->strtab + sym->st_name;
            if (strcmp(sym_name, name) == 0) {
                match.obj = obj;
                match.sym = sym;
                match.address = obj->load_bias + sym->st_value;
                return match;
            }
        }
    } else {
        // Linear fallback (should not happen for shared libraries, but theoretically possible)
        for (size_t j = 0; j < obj->symtab_count; j++) {
            if (probes) (*probes)++;
            Elf64_Sym *sym = &obj->symtab[j];
            if (sym->st_shndx == SHN_UNDEF) continue;
            
            if (require_default && ELF64_ST_VISIBILITY(sym->st_other) != STV_DEFAULT) continue;
            if (require_default && ELF64_ST_BIND(sym->st_info) != STB_GLOBAL && ELF64_ST_BIND(sym->st_info) != STB_WEAK) continue;
            if (!require_default && ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
            const char *sym_name = obj->strtab + sym->st_name;
            if (strcmp(sym_name, name) == 0) {
                match.obj = obj;
                match.sym = sym;
                match.address = obj->load_bias + sym->st_value;
                return match;
            }
        }
    }
    
    return match;
}

// DFS lookup for symbol resolution
static struct symbol_match local_dfs(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, struct loaded_object **visited, size_t *visited_count, struct loaded_object *skip_obj, size_t *probes) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == obj) return match;
    }
    if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) return match;
    
    visited[(*visited_count)++] = obj;
    
    if (obj != skip_obj) {
        match = lookup_symbol_in_object(obj, name, sysv_h, gnu_h, probes, 0);
        if (match.sym) return match;
    }
    
    for (size_t i = 0; i < obj->needed_count; i++) {
        match = local_dfs(obj->needed[i], name, sysv_h, gnu_h, visited, visited_count, skip_obj, probes);
        if (match.sym) return match;
    }
    
    return match;
}

struct symbol_match lookup_symbol_skip(const char *name, struct loaded_object *req_obj, struct loaded_object *skip_obj) {
    uint64_t t_start = stats_get_time_ns();
    size_t probes = 0;

    struct symbol_match match = lookup_internal_symbol(name);
    if (match.sym) {
        stats_record_lookup(1, 0, stats_get_time_ns() - t_start, name);
        return match;
    }

    uint32_t sysv_h = sysv_hash(name);
    uint32_t gnu_h = aether_gnu_hash(name);

    // 1. Search GLOBAL scope
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
        if (obj == skip_obj) continue;
        if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) continue;
        if (obj->visibility != VIS_GLOBAL) continue;
        
        match = lookup_symbol_in_object(obj, name, sysv_h, gnu_h, &probes, 0);
        if (match.sym) {
            stats_record_lookup(1, probes, stats_get_time_ns() - t_start, name);
            return match;
        }
    }
    
    // 2. Search LOCAL scope (dependency graph of req_obj)
    if (req_obj) {
        struct loaded_object *visited[MAX_OBJECTS];
        size_t visited_count = 0;
        match = local_dfs(req_obj, name, sysv_h, gnu_h, visited, &visited_count, skip_obj, &probes);
    }
    
    if (match.sym) {
        stats_record_lookup(1, probes, stats_get_time_ns() - t_start, name);
    } else {
        stats_record_lookup(0, probes, stats_get_time_ns() - t_start, name);
    }
    
    return match;
}

struct symbol_match lookup_symbol(const char *name, struct loaded_object *req_obj) {
    return lookup_symbol_skip(name, req_obj, NULL);
}

// DFS lookup for dlsym
static struct symbol_match dlsym_dfs(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, struct loaded_object **visited, size_t *visited_count, size_t *probes) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == obj) return match;
    }
    if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) return match;
    
    visited[(*visited_count)++] = obj;
    
    // Check this object
    match = lookup_symbol_in_object(obj, name, sysv_h, gnu_h, probes, 1);
    if (match.sym) return match;
    
    // Check dependencies
    for (size_t i = 0; i < obj->needed_count; i++) {
        match = dlsym_dfs(obj->needed[i], name, sysv_h, gnu_h, visited, visited_count, probes);
        if (match.sym) return match;
    }
    
    return match;
}

struct symbol_match dlsym_lookup(struct loaded_object *start_obj, const char *name) {
    uint64_t t_start = stats_get_time_ns();
    size_t probes = 0;
    struct loaded_object *visited[MAX_OBJECTS];
    size_t visited_count = 0;
    
    uint32_t sysv_h = sysv_hash(name);
    uint32_t gnu_h = aether_gnu_hash(name);
    
    struct symbol_match match = dlsym_dfs(start_obj, name, sysv_h, gnu_h, visited, &visited_count, &probes);
    
    if (match.sym) {
        stats_record_lookup(1, probes, stats_get_time_ns() - t_start, name);
    } else {
        stats_record_lookup(0, probes, stats_get_time_ns() - t_start, name);
    }
    
    return match;
}
