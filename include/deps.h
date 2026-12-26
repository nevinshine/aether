#ifndef AETHER_DEPS_H
#define AETHER_DEPS_H

#include "loader.h"

extern char exec_dir[];

int resolve_path(const char *needed_name, char *resolved_path);
void load_dependencies(loader_context_t *ctx, struct loaded_object *obj);
void print_tree(struct loaded_object *obj, int depth);

#endif // AETHER_DEPS_H
