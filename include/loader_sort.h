#ifndef AETHER_LOADER_SORT_H
#define AETHER_LOADER_SORT_H

#include <stddef.h>

void loader_insertion_sort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *));

#endif /* AETHER_LOADER_SORT_H */
