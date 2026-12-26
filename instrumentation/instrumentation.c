#include "instrumentation/instrumentation.h"
#include "loader_format.h"
#include "platform_api.h"

void instrumentation_init(loader_context_t *ctx) {
    trace_init(ctx);
    stats_init(ctx);
    profile_init(ctx);
}

void instrumentation_cleanup(loader_context_t *ctx) {
#if AETHER_GRAPH
    graph_export_dot(ctx);
#endif
    stats_print_summary(ctx);
    profile_print_summary(ctx);
    trace_cleanup(ctx);
}
