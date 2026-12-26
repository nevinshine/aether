#include "loader_mem.h"
#include "loader_string.h"

size_t loader_strlen(const char *s) {
    size_t len = 0;
    while (s[len]) {
        len++;
    }
    return len;
}

int loader_strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

int loader_strncmp(const char *s1, const char *s2, size_t n) {
    if (n == 0) return 0;
    while (n > 1 && *s1 && (*s1 == *s2)) {
        s1++;
        s2++;
        n--;
    }
    return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

char *loader_strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++)) {
        ;
    }
    return dest;
}

char *loader_strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for ( ; i < n; i++) {
        dest[i] = '\0';
    }
    return dest;
}

char *loader_strchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) {
            return (char *)s;
        }
        s++;
    }
    if (c == '\0') {
        return (char *)s;
    }
    return NULL;
}

char *loader_strstr(const char *haystack, const char *needle) {
    if (!*needle) return (char *)haystack;
    const char *p1 = haystack;
    while (*p1) {
        const char *p1_begin = p1, *p2 = needle;
        while (*p1 && *p2 && *p1 == *p2) {
            p1++;
            p2++;
        }
        if (!*p2) return (char *)p1_begin;
        p1 = p1_begin + 1;
    }
    return NULL;
}

#include "loader_memory.h"
char *loader_strdup(loader_context_t *ctx, const char *s) {
    size_t len = loader_strlen(s) + 1;
    char *dup = loader_perm_alloc(ctx, 4 /* ALLOC_STRING */, len);
    if (dup) loader_memcpy(dup, s, len);
    return dup;
}




