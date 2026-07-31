#include "instrumentation/trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static FILE *trace_file = NULL;
static int first_event = 1;

static uint64_t get_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
}

void trace_init(void) {
    const char *trace_path = getenv("AETHER_TRACE");
    if (!trace_path) return;

    trace_file = fopen(trace_path, "w");
    if (trace_file) {
        fprintf(trace_file, "[\n");
    }
}

void trace_cleanup(void) {
    if (trace_file) {
        fprintf(trace_file, "\n]\n");
        fclose(trace_file);
        trace_file = NULL;
    }
}

static void trace_event(const char *ph, const char *name, const char *args) {
    if (!trace_file) return;

    uint64_t ts = get_time_us();
    pid_t pid = getpid();
    pid_t tid = pid; // single-threaded for now

    if (!first_event) {
        fprintf(trace_file, ",\n");
    }
    first_event = 0;

    fprintf(trace_file, "  {\"name\": \"%s\", \"ph\": \"%s\", \"ts\": %lu, \"pid\": %d, \"tid\": %d", name, ph, ts, pid, tid);
    if (args) {
        fprintf(trace_file, ", \"args\": {\"detail\": \"%s\"}", args);
    }
    fprintf(trace_file, "}");
}

void trace_begin(const char *name) {
    trace_event("B", name, NULL);
}

void trace_end(const char *name) {
    trace_event("E", name, NULL);
}

void trace_instant(const char *name, const char *args) {
    trace_event("i", name, args);
}
