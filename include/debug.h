#ifndef AETHER_DEBUG_H
#define AETHER_DEBUG_H

#include <stdint.h>
#include <stddef.h>

#define DBG_LOAD    (1 << 0)
#define DBG_RELOC   (1 << 1)
#define DBG_SYMS    (1 << 2)
#define DBG_TLS     (1 << 3)
#define DBG_DLFCN   (1 << 4)

void debug_init(void);
void aether_log(int category, const char *fmt, ...);

#endif // AETHER_DEBUG_H
