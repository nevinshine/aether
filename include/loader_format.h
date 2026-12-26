#ifndef AETHER_LOADER_FORMAT_H
#define AETHER_LOADER_FORMAT_H

#include <stddef.h>
#include <stdarg.h>

int loader_vsnprintf(char *str, size_t size, const char *format, va_list ap);
int loader_snprintf(char *str, size_t size, const char *format, ...);
int loader_printf(const char *format, ...);
int loader_vfprintf(int fd, const char *format, va_list ap);
int loader_fprintf(int fd, const char *format, ...);

#endif /* AETHER_LOADER_FORMAT_H */
