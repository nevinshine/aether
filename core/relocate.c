#include "debug.h"
#include "boot.h"
#include "loader_context.h"
#include "aether.h"
#include "loader_string.h"
#include "loader_format.h"
#include "platform_api.h"
#include "arch_api.h"
#include "tls.h"
#include "instrumentation/instrumentation.h"

void process_relocations(loader_context_t *ctx, struct loaded_object *obj, int is_plt, int pass) {
    uint64_t hwcap = boot_get_auxv(&ctx->runtime.boot, 16);
    size_t count = format_get_reloc_count(obj, is_plt);
    if (count == 0) return;
    
    for (size_t i = 0; i < count; i++) {
        loader_reloc_t r;
        if (format_get_reloc(obj, i, is_plt, &r) < 0) continue;
        
        int type = r.type;
        uint32_t sym_idx = r.sym;
        
        if (arch_get_reloc_pass(type) != pass) continue;

        void *target = (void *)(obj->load_bias + r.offset);
        uint64_t target_addr = obj->load_bias + r.offset;
        int64_t addend = arch_decode_addend(target, type, r.addend, r.has_explicit_addend);

        profile_reloc_start(ctx);

        uint64_t final_address = 0;
        loader_sym_t sym = {0};
        
        if (arch_get_reloc_pass(type) != 1) {
            // Needs symbol resolution
            loader_sym_t local_sym;
            if (format_get_symbol(obj, sym_idx, &local_sym) == 0) {
                const char *sym_name = local_sym.name;
                struct symbol_match match;
                if (arch_get_reloc_pass(type) == 2) {
                    match = lookup_symbol_skip(ctx, sym_name, obj, obj);
                } else {
                    match = lookup_symbol(ctx, sym_name, obj);
                }
                
                if (!match.found) {
                    if (LOADER_SYMBOL_IS_WEAK(&local_sym)) {
                        // Unresolved weak symbol resolves to 0
                        final_address = 0;
                    } else {
                        loader_fprintf(HOST_STDERR, "Undefined symbol: %s required by %s\n", sym_name, obj->name);
                        host_exit(1);
                    }
                } else {
                    final_address = match.address;
                    sym = match.sym;
                    if (match.found && LOADER_SYMBOL_IS_IFUNC(&sym)) {
                        void *(*resolver)(uint64_t) = (void *(*)(uint64_t))match.address;
                        final_address = (uint64_t)resolver(hwcap);
                        aether_log(DBG_RELOC, "[IFUNC] resolver: 0x%lx, selected: 0x%lx", match.address, final_address);
                    }
                    
                    // TLS relocations need special sym_val
                    int tls_class = arch_classify_tls_reloc(type);
                    if (tls_class == ARCH_TLS_TPOFF) {
                        final_address = (uint64_t)tls_symbol_offset(match.obj, &sym);
                    } else if (tls_class == ARCH_TLS_DTPMOD) {
                        final_address = match.obj->tls_module_id;
                    } else if (tls_class == ARCH_TLS_DTPOFF) {
                        final_address = sym.value;
                    }
                }
            }
        }
        

        arch_reloc_action_t action;
        if (arch_compute_relocation(type, final_address, addend, obj->load_bias, hwcap, target_addr, &action) < 0) {
            loader_fprintf(HOST_STDERR, "Unsupported relocation type: %d\n", type);
            host_exit(1);
        }
        
        if (action.type == ARCH_ACTION_COPY) {
            loader_memcpy(target, (void *)action.value, sym.size);
        } else if (action.type != ARCH_ACTION_NONE) {
            arch_encode_result(target, &action);
        }
        
        profile_reloc_end(ctx, type);
    }
}

void relocate_object(loader_context_t *ctx, struct loaded_object *obj) {
    if (obj->state >= OBJ_RELOCATED) return;
    if (obj->reloc_state == RELOC_IN_PROGRESS) return;
    aether_assert(obj->state == OBJ_TLS_READY || obj->state == OBJ_DEPENDENCIES_LOADED);

    obj->reloc_state = RELOC_IN_PROGRESS;
    aether_log(DBG_RELOC, "Relocating: %s", obj->name);
    
    process_relocations(ctx, obj, 0, 1);
    process_relocations(ctx, obj, 1, 1);
    
    process_relocations(ctx, obj, 0, 2);
    process_relocations(ctx, obj, 1, 2);
    
    process_relocations(ctx, obj, 0, 3);
    process_relocations(ctx, obj, 1, 3);

    if (obj->relro_size > 0) {
        uint64_t start = obj->relro_start & ~(4096ULL - 1);
        uint64_t end = PAGE_ALIGN(obj->relro_start + obj->relro_size);
        if (host_memory_protect((void*)start, end - start, 1) == 0) {
            aether_log(DBG_RELOC, "[RELRO] Protected %lu bytes at %p", end - start, (void*)start);
        } else {
            loader_fprintf(HOST_STDERR, "mprotect relro failed\n");
        }
    }

    obj->reloc_state = RELOC_DONE;
    loader_object_transition(obj, OBJ_RELOCATED);
}

uintptr_t aether_dl_runtime_resolve(size_t reloc_index, struct loaded_object *obj) {
    set_host_fs();
    loader_reloc_t r;
    if (format_get_reloc(obj, reloc_index, 1, &r) < 0) {
        loader_fprintf(HOST_STDERR, "Invalid relocation index %zu", reloc_index);
        host_exit(1);
    }
    
    int sym_idx = r.sym;

    loader_sym_t local_sym;
    if (format_get_symbol(obj, sym_idx, &local_sym) < 0) {
        host_exit(1);
    }

    const char *sym_name = local_sym.name;
    loader_context_t *ctx = obj->ctx;
    uint64_t hwcap = boot_get_auxv(&ctx->runtime.boot, 16);
    struct symbol_match match = lookup_symbol(ctx, sym_name, obj);
    
    if (!match.obj) {
        loader_fprintf(HOST_STDERR, "Undefined symbol: %s", sym_name);
        host_exit(1);
    }


    uint64_t target_val = match.address;
    if (match.found && LOADER_SYMBOL_IS_IFUNC(&match.sym)) {
        void *(*resolver)(uint64_t) = (void *(*)(uint64_t))match.address;
        target_val = (uint64_t)resolver(hwcap);
        aether_log(DBG_RELOC, "[LAZY IFUNC] resolver: 0x%lx, selected: 0x%lx", match.address, target_val);
    }

    void *target = (void *)(obj->load_bias + r.offset);
    uint64_t target_addr = obj->load_bias + r.offset;
    int64_t addend = arch_decode_addend(target, r.type, r.addend, r.has_explicit_addend);

    arch_reloc_action_t action;
    if (arch_compute_relocation(r.type, target_val, addend, obj->load_bias, hwcap, target_addr, &action) < 0) {
        host_exit(1);
    }
    
    if (action.type == ARCH_ACTION_COPY) {
        loader_memcpy(target, (void *)action.value, match.sym.size);
    } else if (action.type != ARCH_ACTION_NONE) {
        arch_encode_result(target, &action);
    }

    aether_log(DBG_RELOC, "[LAZY] Resolved %s at 0x%lx", sym_name, target_val);
    trace_instant(ctx, "lazy binding", sym_name);

    set_guest_fs();
    return target_val;
}
