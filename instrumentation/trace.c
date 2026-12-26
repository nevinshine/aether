#include "instrumentation/trace.h"
#include "loader_format.h"
#include "platform_api.h"
#include "loader_context.h"

static uint64_t get_time_us(void) {
    return host_get_time_ns() / 1000;
}

void trace_init(loader_context_t *ctx) {
    const char *trace_path = host_getenv(ctx, "AETHER_TRACE");
    if (!trace_path) return;

    ctx->runtime.trace.trace_file = host_file_open(trace_path, 0100 | 01 | 01000, 0666);
    if (ctx->runtime.trace.trace_file) {
        ctx->runtime.trace.first_event = 1;
        loader_fprintf(ctx->runtime.trace.trace_file, "[\n");
    }
}

void trace_cleanup(loader_context_t *ctx) {
    if (ctx->runtime.trace.trace_file) {
        loader_fprintf(ctx->runtime.trace.trace_file, "\n]\n");
        host_file_close(ctx->runtime.trace.trace_file);
        ctx->runtime.trace.trace_file = 0;
    }
}

static void trace_event(loader_context_t *ctx, const char *ph, const char *name, const char *args) {
    if (!ctx->runtime.trace.trace_file) return;

    uint64_t ts = get_time_us();
    int pid = host_getpid();
    int tid = pid; // single-threaded for now

    if (!ctx->runtime.trace.first_event) {
        loader_fprintf(ctx->runtime.trace.trace_file, ",\n");
    }
    ctx->runtime.trace.first_event = 0;

    loader_fprintf(ctx->runtime.trace.trace_file, "  {\"name\": \"%s\", \"ph\": \"%s\", \"ts\": %lu, \"pid\": %d, \"tid\": %d", name, ph, ts, pid, tid);
    if (args) {
        loader_fprintf(ctx->runtime.trace.trace_file, ", \"args\": {\"detail\": \"%s\"}", args);
    }
    loader_fprintf(ctx->runtime.trace.trace_file, "}");
}

void trace_begin(loader_context_t *ctx, const char *name) {
    trace_event(ctx, "B", name, NULL);
}

void trace_end(loader_context_t *ctx, const char *name) {
    trace_event(ctx, "E", name, NULL);
}

void trace_instant(loader_context_t *ctx, const char *name, const char *args) {
    trace_event(ctx, "i", name, args);
}
