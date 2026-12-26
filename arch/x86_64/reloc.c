#include "arch_api.h"
#include "aether_elf.h"
#include "loader.h"
#include "loader_string.h"
#include "platform_api.h"
#include "debug.h"

// Hardware capabilities placeholder
static uint64_t get_hwcap(void) {
    return 0; // In reality we get this from auxv
}

int64_t arch_decode_addend(void *target, uint32_t type, int64_t explicit_addend, bool has_explicit_addend) {
    if (type == R_X86_64_JUMP_SLOT) {
        return *(int64_t *)target; // Memory addend for eager resolution
    }
    if (has_explicit_addend) {
        return explicit_addend;
    }
    if (type == R_X86_64_TPOFF32) {
        return *(int32_t *)target;
    }
    return *(int64_t *)target;
}

void arch_encode_result(void *target, arch_reloc_action_t *action) {
    if (action->type == ARCH_ACTION_WRITE32) {
        *(uint32_t *)target = (uint32_t)action->value;
    } else if (action->type == ARCH_ACTION_WRITE64) {
        *(uint64_t *)target = action->value;
    }
}

int arch_compute_relocation(uint32_t type, uint64_t sym_val, int64_t addend, uint64_t load_bias, uint64_t hwcap, uint64_t target_addr, arch_reloc_action_t *action) {
    (void)hwcap; // Might be used later for IRELATIVE
    action->type = ARCH_ACTION_NONE;
    
    switch (type) {
        case R_X86_64_NONE:
            break;
            
        case R_X86_64_RELATIVE:
            action->type = ARCH_ACTION_WRITE64;
            action->value = load_bias + addend;
            break;
            
        case R_X86_64_GLOB_DAT:
            action->type = ARCH_ACTION_WRITE64;
            action->value = sym_val;
            break;
            
        case R_X86_64_JUMP_SLOT:
            action->type = ARCH_ACTION_WRITE64;
            if (sym_val) {
                // Lazy resolver: write resolved address
                action->value = sym_val;
            } else {
                // Eager pass: add bias to fix PLT stub address using the implicit addend read from memory
                action->value = addend + load_bias;
            }
            break;
            
        case R_X86_64_64:
            action->type = ARCH_ACTION_WRITE64;
            action->value = sym_val + addend;
            break;
            
        case R_X86_64_PC32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend - target_addr;
            break;
            
        case R_X86_64_IRELATIVE: {
            uint64_t actual_hwcap = get_hwcap();
            void *(*resolver)(uint64_t) = (void *(*)(uint64_t))(load_bias + addend);
            action->type = ARCH_ACTION_WRITE64;
            action->value = (uint64_t)resolver(actual_hwcap);
            break;
        }
            
        case R_X86_64_COPY:
            action->type = ARCH_ACTION_COPY;
            // value holds the source pointer
            action->value = sym_val;
            break;
            
        case R_X86_64_TPOFF64:
            action->type = ARCH_ACTION_WRITE64;
            action->value = sym_val + addend;
            aether_log(DBG_RELOC, "[TPOFF64] offset=0x%lx", action->value);
            break;
            
        case R_X86_64_TPOFF32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend;
            aether_log(DBG_RELOC, "[TPOFF32] offset=0x%x", (uint32_t)action->value);
            break;

        case R_X86_64_DTPMOD64:
            action->type = ARCH_ACTION_WRITE64;
            action->value = sym_val;
            aether_log(DBG_RELOC, "[DTPMOD64] module_id=%lu", action->value);
            break;
            
        case R_X86_64_DTPOFF64:
            action->type = ARCH_ACTION_WRITE64;
            action->value = sym_val + addend;
            aether_log(DBG_RELOC, "[DTPOFF64] offset=0x%lx", action->value);
            break;
            
        default:
            return -1;
    }
    return 0;
}

int arch_get_reloc_pass(uint32_t type) {
    if (type == R_X86_64_RELATIVE) return 1;
    if (type == R_X86_64_JUMP_SLOT) return 1;
    if (type == R_X86_64_COPY) return 2;
    return 3;
}

int arch_classify_tls_reloc(uint32_t type) {
    if (type == R_X86_64_TPOFF64 || type == R_X86_64_TPOFF32) return ARCH_TLS_TPOFF;
    if (type == R_X86_64_DTPMOD64) return ARCH_TLS_DTPMOD;
    if (type == R_X86_64_DTPOFF64) return ARCH_TLS_DTPOFF;
    return ARCH_TLS_NONE;
}
