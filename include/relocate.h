#ifndef AETHER_RELOCATE_H
#define AETHER_RELOCATE_H

#include "loader.h"

void process_relocations(struct loaded_object *obj, Elf64_Rela *relas, size_t count, int pass);
void relocate_object(struct loaded_object *obj);

#endif // AETHER_RELOCATE_H
