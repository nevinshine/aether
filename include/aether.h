#ifndef AETHER_H
#define AETHER_H

#include <stdint.h>
#include <stddef.h>

#include "aether_elf.h"
#include "loader.h"
#include "deps.h"
#include "symbols.h"
#include "relocate.h"
#include "constructors.h"
#include "dlfcn.h"

void loader_lock(void);
void loader_unlock(void);

// Global context
extern struct loader_context ctx;

#endif // AETHER_H
