#ifndef AETHER_RELOCATE_H
#define AETHER_RELOCATE_H

#include "loader.h"

void process_relocations(loader_context_t *ctx, struct loaded_object *obj, int is_plt, int pass);
void relocate_object(loader_context_t *ctx, struct loaded_object *obj);

#endif // AETHER_RELOCATE_H
