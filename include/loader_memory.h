#ifndef AETHER_LOADER_MEMORY_H
#define AETHER_LOADER_MEMORY_H

#include <stddef.h>

void *loader_memcpy(void *dest, const void *src, size_t n);
void *loader_memset(void *s, int c, size_t n);
void *loader_memmove(void *dest, const void *src, size_t n);
int loader_memcmp(const void *s1, const void *s2, size_t n);

#endif /* AETHER_LOADER_MEMORY_H */
