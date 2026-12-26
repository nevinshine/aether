#ifndef AETHER_LOADER_OUTPUT_H
#define AETHER_LOADER_OUTPUT_H

#include <stddef.h>

/* Minimal output abstraction to decouple formatting from platform specific IO */
void loader_output_write(int fd, const char *buf, size_t count);

#endif /* AETHER_LOADER_OUTPUT_H */
