#ifndef AETHER_SYMBOLS_H
#define AETHER_SYMBOLS_H

#include "loader.h"
#include "loader_context.h"

struct symbol_match {
    struct loaded_object *obj;
    loader_sym_t sym;
    uintptr_t address;
    int found;
};

struct symbol_match lookup_symbol(loader_context_t *ctx, const char *name, struct loaded_object *req_obj);
struct symbol_match lookup_symbol_skip(loader_context_t *ctx, const char *name, struct loaded_object *req_obj, struct loaded_object *skip_obj);
struct symbol_match dlsym_lookup(loader_context_t *ctx, struct loaded_object *start_obj, const char *name);

#endif // AETHER_SYMBOLS_H
