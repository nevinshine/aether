#include "debug.h"
#include "aether.h"
#include "tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/auxv.h>
#include "instrumentation/instrumentation.h"

void process_relocations(struct loaded_object *obj, Elf64_Rela *relas, size_t count, int pass) {
    if (!relas) return;
    for (size_t i = 0; i < count; i++) {
        Elf64_Rela *r = &relas[i];
        int type = ELF64_R_TYPE(r->r_info);
        uint32_t sym_idx = ELF64_R_SYM(r->r_info);

        if (pass == 1 && type != R_X86_64_RELATIVE) continue;
        if (pass == 2 && type != R_X86_64_COPY) continue;
        if (pass == 3 && type != R_X86_64_GLOB_DAT && type != R_X86_64_JUMP_SLOT && type != R_X86_64_64 && type != R_X86_64_TPOFF64 && type != R_X86_64_TPOFF32 && type != R_X86_64_DTPMOD64 && type != R_X86_64_DTPOFF64 && type != R_X86_64_IRELATIVE) continue;

        profile_reloc_start();

        uint64_t *target = (uint64_t *)(obj->load_bias + r->r_offset);

        if (type == R_X86_64_RELATIVE) {
            *target = obj->load_bias + r->r_addend;
            aether_log(DBG_RELOC, "[RELATIVE] target=%p, val=0x%lx", (void*)target, *target);
            profile_reloc_end(type);
            continue;
        }
        
        if (type == R_X86_64_IRELATIVE) {
            void *(*resolver)(uint64_t) = (void *(*)(uint64_t))(obj->load_bias + r->r_addend);
            uint64_t hwcap = getauxval(AT_HWCAP);
            *target = (uint64_t)resolver(hwcap);
            aether_log(DBG_RELOC, "[IRELATIVE] target=%p, val=0x%lx", (void*)target, *target);
            profile_reloc_end(type);
            continue;
        }

        if (type == R_X86_64_JUMP_SLOT) {
            // The static linker pre-fills the GOT entry with the relative offset 
            // of the PLT push instruction. For PIE, we just add the load bias.
            *target += obj->load_bias;
            profile_reloc_end(type);
            continue;
        }

        const char *sym_name = obj->strtab + obj->symtab[sym_idx].st_name;
        
        struct symbol_match match;
        if (type == R_X86_64_COPY) {
            match = lookup_symbol_skip(sym_name, obj, obj);
        } else {
            match = lookup_symbol(sym_name, obj);
        }

        if (!match.obj) {
            if (ELF64_ST_BIND(obj->symtab[sym_idx].st_info) == STB_WEAK) {
                // Unresolved weak symbol resolves to 0
                match.address = 0;
            } else {
                fprintf(stderr, "Undefined symbol: %s required by %s\n", sym_name, obj->name);
                exit(1);
            }
        }
        
        uint64_t final_address = match.address;
        if (match.sym && ELF64_ST_TYPE(match.sym->st_info) == STT_GNU_IFUNC) {
            void *(*resolver)(uint64_t) = (void *(*)(uint64_t))match.address;
            uint64_t hwcap = getauxval(AT_HWCAP);
            final_address = (uint64_t)resolver(hwcap);
            aether_log(DBG_RELOC, "[IFUNC] resolver: 0x%lx, selected: 0x%lx", match.address, final_address);
        }

        if (type == R_X86_64_COPY) {
            if (obj->symtab[sym_idx].st_size != match.sym->st_size) {
                fprintf(stderr, "Warning: COPY relocation size mismatch for %s", sym_name);
            }
            memcpy(target, (void*)final_address, match.sym->st_size);
            aether_log(DBG_RELOC, "[COPY] symbol=%s, size=%lu, target=%p", sym_name, match.sym->st_size, (void*)target);
        } else if (type == R_X86_64_GLOB_DAT || type == R_X86_64_64) {
            if (type == R_X86_64_64) {
                *target = final_address + r->r_addend;
            } else {
                *target = final_address;
            }
            aether_log(DBG_RELOC, "[%s] symbol=%s, defined_in=%s, runtime_addr=0x%lx, target=%p", 
                type == R_X86_64_GLOB_DAT ? "GLOB_DAT" : "64", 
                sym_name, match.obj->name, final_address, (void*)target);
        } else if (type == R_X86_64_TPOFF64) {
            *target = (uint64_t)(tls_symbol_offset(match.obj, match.sym) + r->r_addend);
            aether_log(DBG_RELOC, "[TPOFF64] symbol=%s, offset=0x%lx", sym_name, *target);
        } else if (type == R_X86_64_TPOFF32) {
            uint32_t *target32 = (uint32_t *)target;
            *target32 = (uint32_t)(tls_symbol_offset(match.obj, match.sym) + r->r_addend);
            aether_log(DBG_RELOC, "[TPOFF32] symbol=%s, offset=0x%x", sym_name, *target32);
        } else if (type == R_X86_64_DTPMOD64) {
            *target = match.obj->tls_module_id;
            aether_log(DBG_RELOC, "[DTPMOD64] symbol=%s, module_id=%lu", sym_name, *target);
        } else if (type == R_X86_64_DTPOFF64) {
            *target = match.sym->st_value + r->r_addend;
            aether_log(DBG_RELOC, "[DTPOFF64] symbol=%s, offset=0x%lx", sym_name, *target);
        } else {
            fprintf(stderr, "Unsupported relocation type: %d", type);
            exit(1);
        }
        profile_reloc_end(type);
    }
}

void relocate_object(struct loaded_object *obj) {
    if (obj->state >= OBJ_RELOCATED) return;

    aether_log(DBG_RELOC, "Relocating: %s", obj->name);
    
    process_relocations(obj, obj->rela, obj->rela_count, 1);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 1);
    
    process_relocations(obj, obj->rela, obj->rela_count, 2);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 2);
    
    process_relocations(obj, obj->rela, obj->rela_count, 3);
    process_relocations(obj, obj->jmprel, obj->pltrel_count, 3);

    if (obj->relro_size > 0) {
        uint64_t start = PAGE_ALIGN(obj->load_bias + obj->relro_start);
        uint64_t end = PAGE_ALIGN(obj->load_bias + obj->relro_start + obj->relro_size + PAGE_SIZE - 1);
        if (mprotect((void*)start, end - start, PROT_READ) == 0) {
            aether_log(DBG_RELOC, "[RELRO] Protected %lu bytes at %p", end - start, (void*)start);
        } else {
            perror("mprotect relro");
        }
    }

    obj->state = OBJ_RELOCATED;
}

uintptr_t aether_dl_runtime_resolve(size_t reloc_index, struct loaded_object *obj) {
    set_host_fs();
    if (reloc_index >= obj->pltrel_count) {
        fprintf(stderr, "Invalid relocation index %zu", reloc_index);
        exit(1);
    }

    Elf64_Rela *r = &obj->jmprel[reloc_index];
    int type = ELF64_R_TYPE(r->r_info);
    int sym_idx = ELF64_R_SYM(r->r_info);

    if (type != R_X86_64_JUMP_SLOT) {
        fprintf(stderr, "Unexpected relocation type in PLT: %d", type);
        exit(1);
    }

    const char *sym_name = obj->strtab + obj->symtab[sym_idx].st_name;
    struct symbol_match match = lookup_symbol(sym_name, obj);
    
    if (!match.obj) {
        fprintf(stderr, "Undefined symbol: %s", sym_name);
        exit(1);
    }

    uint64_t target_val = match.address;
    if (match.sym && ELF64_ST_TYPE(match.sym->st_info) == STT_GNU_IFUNC) {
        void *(*resolver)(uint64_t) = (void *(*)(uint64_t))match.address;
        uint64_t hwcap = getauxval(AT_HWCAP);
        target_val = (uint64_t)resolver(hwcap);
        aether_log(DBG_RELOC, "[LAZY IFUNC] resolver: 0x%lx, selected: 0x%lx", match.address, target_val);
    }

    uint64_t *got_entry = (uint64_t *)(obj->load_bias + r->r_offset);
    *got_entry = target_val;

    aether_log(DBG_RELOC, "[LAZY] Resolved %s at 0x%lx", sym_name, target_val);
    trace_instant("lazy binding", sym_name);

    set_guest_fs();
    return target_val;
}
