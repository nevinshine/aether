#include "instrumentation/profile.h"
#include "loader_format.h"
#include "platform_api.h"
#include "loader_context.h"

static uint64_t get_time_ns(void) {
    return host_get_time_ns();
}

void profile_init(loader_context_t *ctx) {
    if (host_getenv(ctx, "AETHER_STATS")) {
        ctx->runtime.profile.enabled = 1;
    }
}

void profile_reloc_start(loader_context_t *ctx) {
    if (!ctx->runtime.profile.enabled) return;
    ctx->runtime.profile.current_reloc_start = get_time_ns();
}

void profile_reloc_end(loader_context_t *ctx, int type) {
    if (!ctx->runtime.profile.enabled) return;
    uint64_t end = get_time_ns();
    uint64_t duration = end - ctx->runtime.profile.current_reloc_start;
    
    if (type >= 0 && type < MAX_RELOC_TYPES) {
        ctx->runtime.profile.relocs[type].count++;
        ctx->runtime.profile.relocs[type].total_ns += duration;
        if (duration > ctx->runtime.profile.relocs[type].max_ns) {
            ctx->runtime.profile.relocs[type].max_ns = duration;
        }
    }
}

static const char *get_reloc_name(int type) {
    switch (type) {
        // x86_64 relocation types
        case 1: return "64";
        case 5: return "COPY";
        case 6: return "GLOB_DAT";
        case 7: return "JUMP_SLOT";
        case 8: return "RELATIVE";
        case 16: return "DTPMOD64";
        case 17: return "DTPOFF64";
        case 18: return "TPOFF64";
        case 37: return "TPOFF32";
        default: return "UNKNOWN";
    }
}

void profile_print_summary(loader_context_t *ctx) {
    if (!ctx->runtime.profile.enabled) return;
    
    loader_fprintf(HOST_STDERR, "\n[Relocation Profiling]\n");
    loader_fprintf(HOST_STDERR, "%-15s %-10s %-15s %-15s %-15s\n", "Type", "Count", "Total (us)", "Avg (us)", "Max (us)");
    for (int i = 0; i < MAX_RELOC_TYPES; i++) {
        if (ctx->runtime.profile.relocs[i].count > 0) {
            size_t total_us = ctx->runtime.profile.relocs[i].total_ns / 1000;
            size_t avg_us = total_us / ctx->runtime.profile.relocs[i].count;
            size_t max_us = ctx->runtime.profile.relocs[i].max_ns / 1000;
            loader_fprintf(HOST_STDERR, "%-15s %-10zu %-15zu %-15zu %-15zu\n",
                get_reloc_name(i),
                ctx->runtime.profile.relocs[i].count,
                total_us,
                avg_us,
                max_us);
        }
    }
}
