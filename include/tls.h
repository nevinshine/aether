#ifndef AETHER_TLS_H
#define AETHER_TLS_H

#include "loader.h"
#include <stdint.h>

void allocate_tls_block(struct loaded_object **objects, size_t count);
intptr_t tls_symbol_offset(struct loaded_object *obj, const Elf64_Sym *sym);

void set_guest_fs(void);
void set_host_fs(void);

#endif // AETHER_TLS_H
