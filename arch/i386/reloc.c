#include "arch_api.h"
#include "aether_elf.h"

int arch_get_reloc_pass(uint32_t type) {
    if (type == R_386_RELATIVE) return 1;
    if (type == R_386_COPY) return 2;
    return 3;
}

int arch_classify_tls_reloc(uint32_t type) {
    if (type == R_386_TLS_TPOFF) return ARCH_TLS_TPOFF;
    if (type == R_386_TLS_DTPMOD32) return ARCH_TLS_DTPMOD;
    if (type == R_386_TLS_DTPOFF32) return ARCH_TLS_DTPOFF;
    return ARCH_TLS_NONE;
}

int64_t arch_decode_addend(void *target, uint32_t reloc_type, int64_t explicit_addend, bool has_explicit_addend) {
    if (has_explicit_addend) {
        return explicit_addend;
    }
    switch (reloc_type) {
        case R_386_32:
        case R_386_PC32:
        case R_386_GLOB_DAT:
        case R_386_JMP_SLOT:
        case R_386_RELATIVE:
        case R_386_TLS_TPOFF:
        case R_386_TLS_DTPMOD32:
        case R_386_TLS_DTPOFF32:
            return *(int32_t *)target;
        default:
            return 0;
    }
}

int arch_compute_relocation(uint32_t type, uint64_t sym_val, int64_t addend, uint64_t load_bias, uint64_t hwcap, uint64_t target_addr, arch_reloc_action_t *action) {
    (void)hwcap;
    action->type = ARCH_ACTION_NONE;
    
    switch (type) {
        case R_386_NONE:
            break;
            
        case R_386_RELATIVE:
            action->type = ARCH_ACTION_WRITE32;
            action->value = load_bias + addend;
            break;
            
        case R_386_GLOB_DAT:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val;
            break;
            
        case R_386_JMP_SLOT:
            action->type = ARCH_ACTION_WRITE32;
            if (sym_val) {
                action->value = sym_val;
            } else {
                action->value = addend + load_bias;
            }
            break;
            
        case R_386_32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend;
            break;
            
        case R_386_PC32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend - target_addr;
            break;
            
        case R_386_COPY:
            action->type = ARCH_ACTION_COPY;
            action->value = sym_val;
            break;
            
        case R_386_TLS_TPOFF:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend;
            break;
            
        case R_386_TLS_DTPMOD32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val;
            break;
            
        case R_386_TLS_DTPOFF32:
            action->type = ARCH_ACTION_WRITE32;
            action->value = sym_val + addend;
            break;
            
        default:
            return -1;
    }
    
    return 0;
}

void arch_encode_result(void *target, arch_reloc_action_t *action) {
    if (action->type == ARCH_ACTION_WRITE32) {
        *(uint32_t *)target = (uint32_t)action->value;
    } else if (action->type == ARCH_ACTION_WRITE64) {
        *(uint64_t *)target = action->value;
    }
}
