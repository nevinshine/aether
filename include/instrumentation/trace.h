#ifndef AETHER_TRACE_H
#define AETHER_TRACE_H

#include <stdint.h>

void trace_init(void);
void trace_cleanup(void);

// Duration events
void trace_begin(const char *name);
void trace_end(const char *name);

// Instant events
void trace_instant(const char *name, const char *args);

#endif // AETHER_TRACE_H
