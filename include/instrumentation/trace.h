#ifndef AETHER_TRACE_H
#define AETHER_TRACE_H

#include <stdint.h>

typedef struct {
    int trace_file;
    int first_event;
} loader_trace_t;

struct loader_context;

void trace_init(struct loader_context *ctx);
void trace_cleanup(struct loader_context *ctx);

// Duration events
void trace_begin(struct loader_context *ctx, const char *name);
void trace_end(struct loader_context *ctx, const char *name);

// Instant events
void trace_instant(struct loader_context *ctx, const char *name, const char *args);

#endif // AETHER_TRACE_H
