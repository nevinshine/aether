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

// DFS lookup for symbol resolution
static struct symbol_match local_dfs(struct loaded_object *obj, const char *name, struct loaded_object **visited, size_t *visited_count, struct loaded_object *skip_obj, size_t *probes) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == obj) return match;
    }
    if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) return match;
    
    visited[(*visited_count)++] = obj;
    
    if (obj != skip_obj && obj->symtab && obj->strtab && obj->hash) {
        for (size_t j = 0; j < obj->symtab_count; j++) {
            Elf64_Sym *sym = &obj->symtab[j];
            if (sym->st_shndx == SHN_UNDEF) continue;
            if (ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
            const char *sym_name = obj->strtab + sym->st_name;
            if (probes) (*probes)++;
            if (strcmp(sym_name, name) == 0) {
                match.obj = obj;
                match.sym = sym;
                match.address = obj->load_bias + sym->st_value;
                return match;
            }
        }
    }
    
    for (size_t i = 0; i < obj->needed_count; i++) {
        match = local_dfs(obj->needed[i], name, visited, visited_count, skip_obj, probes);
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

    // 1. Search GLOBAL scope
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
        if (obj == skip_obj) continue;
        if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) continue;
        if (obj->visibility != VIS_GLOBAL) continue;
        if (!obj->symtab || !obj->strtab || !obj->hash) continue;
        
        for (size_t j = 0; j < obj->symtab_count; j++) {
            Elf64_Sym *sym = &obj->symtab[j];
            if (sym->st_shndx == SHN_UNDEF) continue;
            if (ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
            const char *sym_name = obj->strtab + sym->st_name;
            probes++;
            if (strcmp(sym_name, name) == 0) {
                match.obj = obj;
                match.sym = sym;
                match.address = obj->load_bias + sym->st_value;
                stats_record_lookup(1, probes, stats_get_time_ns() - t_start, name);
                return match;
            }
        }
    }
    
    // 2. Search LOCAL scope (dependency graph of req_obj)
    if (req_obj) {
        struct loaded_object *visited[MAX_OBJECTS];
        size_t visited_count = 0;
        match = local_dfs(req_obj, name, visited, &visited_count, skip_obj, &probes);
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
static struct symbol_match dlsym_dfs(struct loaded_object *obj, const char *name, struct loaded_object **visited, size_t *visited_count, size_t *probes) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < *visited_count; i++) {
        if (visited[i] == obj) return match;
    }
    if (obj->state == OBJ_UNMAPPED || obj->state == OBJ_UNLOADING) return match;
    
    visited[(*visited_count)++] = obj;
    
    // Check this object
    if (obj->symtab && obj->strtab && obj->hash) {
        for (size_t j = 0; j < obj->symtab_count; j++) {
            Elf64_Sym *sym = &obj->symtab[j];
            if (sym->st_shndx == SHN_UNDEF) continue;
            
            // Only global default-visible symbols participate
            if (ELF64_ST_BIND(sym->st_info) != STB_GLOBAL && ELF64_ST_BIND(sym->st_info) != STB_WEAK) continue;
            if (ELF64_ST_VISIBILITY(sym->st_other) != STV_DEFAULT) continue;
            
            const char *sym_name = obj->strtab + sym->st_name;
            if (probes) (*probes)++;
            if (strcmp(sym_name, name) == 0) {
                match.obj = obj;
                match.sym = sym;
                match.address = obj->load_bias + sym->st_value;
                return match;
            }
        }
    }
    
    // Check dependencies
    for (size_t i = 0; i < obj->needed_count; i++) {
        match = dlsym_dfs(obj->needed[i], name, visited, visited_count, probes);
        if (match.sym) return match;
    }
    
    return match;
}

struct symbol_match dlsym_lookup(struct loaded_object *start_obj, const char *name) {
    uint64_t t_start = stats_get_time_ns();
    size_t probes = 0;
    struct loaded_object *visited[MAX_OBJECTS];
    size_t visited_count = 0;
    struct symbol_match match = dlsym_dfs(start_obj, name, visited, &visited_count, &probes);
    
    if (match.sym) {
        stats_record_lookup(1, probes, stats_get_time_ns() - t_start, name);
    } else {
        stats_record_lookup(0, probes, stats_get_time_ns() - t_start, name);
    }
    
    return match;
}
