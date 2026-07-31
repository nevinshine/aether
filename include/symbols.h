#ifndef AETHER_SYMBOLS_H
#define AETHER_SYMBOLS_H

#include "loader.h"

struct symbol_match {
    struct loaded_object *obj;
    Elf64_Sym *sym;
    uintptr_t address;
};

struct symbol_match lookup_symbol(const char *name);
struct symbol_match lookup_symbol_skip(const char *name, struct loaded_object *skip_obj);

#endif // AETHER_SYMBOLS_H
