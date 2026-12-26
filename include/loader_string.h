#ifndef AETHER_LOADER_STRING_H
#define AETHER_LOADER_STRING_H

#include "loader_context.h"

#include <stddef.h>

size_t loader_strlen(const char *s);
int loader_strcmp(const char *s1, const char *s2);
int loader_strncmp(const char *s1, const char *s2, size_t n);
char *loader_strcpy(char *dest, const char *src);
char *loader_strncpy(char *dest, const char *src, size_t n);
char *loader_strchr(const char *s, int c);
char *loader_strstr(const char *haystack, const char *needle);

#endif /* AETHER_LOADER_STRING_H */

char *loader_strdup(loader_context_t *ctx, const char *s);

int loader_memcmp(const void *s1, const void *s2, size_t n);

void *loader_memset(void *s, int c, size_t n);
void *loader_memcpy(void *dest, const void *src, size_t n);
