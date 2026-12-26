#ifndef AETHER_H
#define AETHER_H

#include "config.h"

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

#endif // AETHER_H
