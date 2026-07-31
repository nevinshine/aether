#include "aether.h"
#include "tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void process_relocations(struct loaded_object *obj, Elf64_Rela *relas, size_t count, int pass) {
    if (!relas) return;
    for (size_t i = 0; i < count; i++) {
        Elf64_Rela *r = &relas[i];
        int type = ELF64_R_TYPE(r->r_info);
        uint32_t sym_idx = ELF64_R_SYM(r->r_info);

        if (pass == 1 && type != R_X86_64_RELATIVE) continue;
        if (pass == 2 && type != R_X86_64_COPY) continue;
        if (pass == 3 && type != R_X86_64_GLOB_DAT && type != R_X86_64_JUMP_SLOT && type != R_X86_64_64 && type != R_X86_64_TPOFF64 && type != R_X86_64_TPOFF32 && type != R_X86_64_DTPMOD64 && type != R_X86_64_DTPOFF64) continue;

        uint64_t *target = (uint64_t *)(obj->load_bias + r->r_offset);

        if (type == R_X86_64_RELATIVE) {
            *target = obj->load_bias + r->r_addend;
            printf("  [RELATIVE] target=%p, val=0x%lx\n", (void*)target, *target);
            continue;
        }

        if (type == R_X86_64_JUMP_SLOT) {
            // The static linker pre-fills the GOT entry with the relative offset 
            // of the PLT push instruction. For PIE, we just add the load bias.
            *target += obj->load_bias;
            continue;
        }

        const char *sym_name = obj->strtab + obj->symtab[sym_idx].st_name;
        
        struct symbol_match match;
        if (type == R_X86_64_COPY) {
            match = lookup_symbol_skip(sym_name, obj);
        } else {
            match = lookup_symbol(sym_name);
        }

        if (!match.obj) {
            fprintf(stderr, "Undefined symbol: %s required by %s\n", sym_name, obj->name);
            exit(1);
        }

        if (type == R_X86_64_COPY) {
            if (obj->symtab[sym_idx].st_size != match.sym->st_size) {
                fprintf(stderr, "Warning: COPY relocation size mismatch for %s\n", sym_name);
            }
            memcpy(target, (void*)match.address, match.sym->st_size);
            printf("  [COPY] symbol=%s, size=%lu, target=%p\n", sym_name, match.sym->st_size, (void*)target);
        } else if (type == R_X86_64_GLOB_DAT || type == R_X86_64_64) {
            if (type == R_X86_64_64) {
                *target = match.address + r->r_addend;
            } else {
                *target = match.address;
            }
            printf("  [%s] symbol=%s, defined_in=%s, runtime_addr=0x%lx, target=%p\n", 
                type == R_X86_64_GLOB_DAT ? "GLOB_DAT" : "64", 
                sym_name, match.obj->name, match.address, (void*)target);
        } else if (type == R_X86_64_TPOFF64) {
            *target = (uint64_t)(tls_symbol_offset(match.obj, match.sym) + r->r_addend);
            printf("  [TPOFF64] symbol=%s, offset=0x%lx\n", sym_name, *target);
        } else if (type == R_X86_64_TPOFF32) {
            uint32_t *target32 = (uint32_t *)target;
            *target32 = (uint32_t)(tls_symbol_offset(match.obj, match.sym) + r->r_addend);
            printf("  [TPOFF32] symbol=%s, offset=0x%x\n", sym_name, *target32);
        } else if (type == R_X86_64_DTPMOD64) {
            *target = match.obj->tls_module_id;
            printf("  [DTPMOD64] symbol=%s, module_id=%lu\n", sym_name, *target);
        } else if (type == R_X86_64_DTPOFF64) {
            *target = match.sym->st_value + r->r_addend;
            printf("  [DTPOFF64] symbol=%s, offset=0x%lx\n", sym_name, *target);
        } else {
            fprintf(stderr, "Unsupported relocation type: %d\n", type);
            exit(1);
        }
    }
}

void relocate_object(struct loaded_object *obj) {
    if (obj->state >= OBJ_RELOCATED) return;

    printf("Relocating: %s\n", obj->name);
    
    process_relocations(obj, obj->rela, obj->rela_count, 1);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 1);
    
    process_relocations(obj, obj->rela, obj->rela_count, 2);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 2);
    
    process_relocations(obj, obj->rela, obj->rela_count, 3);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 3);

    obj->state = OBJ_RELOCATED;
}

uintptr_t aether_dl_runtime_resolve(size_t reloc_index, struct loaded_object *obj) {
    set_host_fs();
    if (reloc_index >= obj->pltrel_count) {
        fprintf(stderr, "Invalid relocation index %zu\n", reloc_index);
        exit(1);
    }

    Elf64_Rela *r = &obj->jmprel[reloc_index];
    int type = ELF64_R_TYPE(r->r_info);
    int sym_idx = ELF64_R_SYM(r->r_info);

    if (type != R_X86_64_JUMP_SLOT) {
        fprintf(stderr, "Unexpected relocation type in PLT: %d\n", type);
        exit(1);
    }

    const char *sym_name = obj->strtab + obj->symtab[sym_idx].st_name;
    struct symbol_match match = lookup_symbol(sym_name);
    
    if (!match.obj) {
        fprintf(stderr, "Undefined symbol: %s\n", sym_name);
        exit(1);
    }

    uint64_t target_val = match.address;
    uint64_t *got_entry = (uint64_t *)(obj->load_bias + r->r_offset);
    *got_entry = target_val;

    printf("  [LAZY] Resolved %s at 0x%lx\n", sym_name, target_val);

    set_guest_fs();
    return target_val;
}
