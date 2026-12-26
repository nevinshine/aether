#ifndef AETHER_TLS_H
#define AETHER_TLS_H

#include "loader.h"
#include <stdint.h>

void allocate_tls_block(struct loaded_object **objects, size_t count);
intptr_t tls_symbol_offset(struct loaded_object *obj, const loader_sym_t *sym);

void set_guest_fs(void);
void set_host_fs(void);

typedef struct {
    unsigned long int ti_module;
    unsigned long int ti_offset;
} tls_index;

void *tls_module_base(size_t module_id);
void *aether_tls_get_addr(tls_index *ti);

#endif // AETHER_TLS_H
void aether_register_tls_module(loader_context_t *ctx, struct loaded_object *obj);
