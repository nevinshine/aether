#ifndef AETHER_ARCH_API_H
#define AETHER_ARCH_API_H

#include "format_api.h"
#include "loader_context.h"

#define ARCH_ACTION_NONE    0
#define ARCH_ACTION_WRITE32 1
#define ARCH_ACTION_WRITE64 2
#define ARCH_ACTION_COPY    3

typedef struct {
    int type;
    uint64_t value;
} arch_reloc_action_t;

int64_t arch_decode_addend(void *target, uint32_t reloc_type, int64_t explicit_addend, bool has_explicit_addend);
int arch_compute_relocation(uint32_t type, uint64_t sym_val, int64_t addend, uint64_t load_bias, uint64_t hwcap, uint64_t target_addr, arch_reloc_action_t *action);
void arch_encode_result(void *target, arch_reloc_action_t *action);
int arch_get_reloc_pass(uint32_t type);

// TLS relocation classification
#define ARCH_TLS_NONE   0
#define ARCH_TLS_TPOFF  1
#define ARCH_TLS_DTPMOD 2
#define ARCH_TLS_DTPOFF 3
int arch_classify_tls_reloc(uint32_t type);
#endif // AETHER_ARCH_API_H
