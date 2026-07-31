#include "instrumentation/instrumentation.h"
#include <stdio.h>

void instrumentation_init(void) {
    trace_init();
    stats_init();
    profile_init();
}

void instrumentation_cleanup(void) {
    graph_export_dot();
    stats_print_summary();
    profile_print_summary();
    trace_cleanup();
    fflush(stdout);
    fflush(stderr);
}
