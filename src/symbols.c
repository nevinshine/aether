#include "aether.h"
#include <string.h>

struct symbol_match lookup_symbol(const char *name) {
    struct symbol_match match = {0};
    
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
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
