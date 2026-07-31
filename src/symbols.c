#include "aether.h"
#include "tls.h"
#include <string.h>
#include <stdio.h>

static struct loaded_object internal_obj = { .name = "[aether-internal]" };
static Elf64_Sym internal_sym = {0};

static struct symbol_match lookup_internal_symbol(const char *name) {
    struct symbol_match match = {0};
    if (strcmp(name, "__tls_get_addr") == 0) {
        match.obj = &internal_obj;
        match.sym = &internal_sym;
        match.address = (uintptr_t)&aether_tls_get_addr;
    }
    return match;
}

struct symbol_match lookup_symbol_skip(const char *name, struct loaded_object *skip_obj) {
    struct symbol_match match = lookup_internal_symbol(name);
    if (match.sym) return match;

    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
        if (obj == skip_obj) continue;
        if (!obj->symtab || !obj->strtab || !obj->hash) continue;
        
        for (size_t j = 0; j < obj->symtab_count; j++) {
            Elf64_Sym *sym = &obj->symtab[j];
            
            if (sym->st_shndx == SHN_UNDEF) continue;
            if (ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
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

struct symbol_match lookup_symbol(const char *name) {
    return lookup_symbol_skip(name, NULL);
}
