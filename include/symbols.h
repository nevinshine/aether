#ifndef AETHER_SYMBOLS_H
#define AETHER_SYMBOLS_H

#include "loader.h"

struct symbol_match {
    struct loaded_object *obj;
    Elf64_Sym *sym;
    uintptr_t address;
};

struct symbol_match lookup_symbol(const char *name, struct loaded_object *req_obj);
struct symbol_match lookup_symbol_skip(const char *name, struct loaded_object *req_obj, struct loaded_object *skip_obj);
struct symbol_match dlsym_lookup(struct loaded_object *start_obj, const char *name);

#endif // AETHER_SYMBOLS_H
