#include "aether.h"
#include "instrumentation/stats.h"
#include "loader_mem.h"
#include "loader_format.h"
#include "platform_api.h"

#include "loader_string.h"
#include "loader_memory.h"
#include "loader_sort.h"

void stats_init(loader_context_t *ctx) {
    if (host_getenv(ctx, "AETHER_STATS")) {
        ctx->runtime.stats.enabled = 1;
    }
}

void stats_record_lookup(loader_context_t *ctx, int success, size_t probes, uint64_t time_ns, const char *symbol_name) {
    loader_stats_t *s = &ctx->runtime.stats;
    if (!s->enabled) return;
    
    s->lookup_total++;
    if (success) s->lookup_success++;
    else s->lookup_failed++;
    
    s->probe_total += probes;
    if (probes > s->probe_max) s->probe_max = probes;
    
    s->lookup_time_total_ns += time_ns;
    
    // Heatmap update
    if (symbol_name) {
        for (size_t i = 0; i < s->heatmap_count; i++) {
            if (loader_strcmp(s->heatmap[i].name, symbol_name) == 0) {
                s->heatmap[i].count++;
                return;
            }
        }
        if (s->heatmap_count < MAX_HEATMAP) {
            
            s->heatmap[s->heatmap_count].name = loader_perm_strdup(ctx, ALLOC_SYMBOL, symbol_name);
            s->heatmap[s->heatmap_count].count = 1;
            s->heatmap_count++;
        }
    }
}

void stats_record_gnu_hash(loader_context_t *ctx, int bloom_reject, size_t bucket_probes) {
    loader_stats_t *s = &ctx->runtime.stats;
    if (!s->enabled) return;
    s->gnu_hash_lookups++;
    if (bloom_reject) {
        s->gnu_hash_bloom_rejects++;
    } else {
        s->gnu_hash_probes += bucket_probes;
        if (bucket_probes > s->gnu_hash_max_probes) {
            s->gnu_hash_max_probes = bucket_probes;
        }
    }
}

void stats_record_phase(loader_context_t *ctx, const char *phase_name, uint64_t duration_ns) {
    loader_stats_t *s = &ctx->runtime.stats;
    if (!s->enabled) return;
    if (s->phase_count < MAX_PHASES) {
        loader_strncpy(s->phases[s->phase_count].name, phase_name, 63);
        s->phases[s->phase_count].name[63] = '\0';
        s->phases[s->phase_count].duration_ns = duration_ns;
        s->phase_count++;
    }
}

// Qsort helper for heatmap
static int heat_cmp(const void *a, const void *b) {
    const struct heat_entry *ea = a;
    const struct heat_entry *eb = b;
    if (ea->count < eb->count) return 1;
    if (ea->count > eb->count) return -1;
    return 0;
}

void stats_print_summary(loader_context_t *ctx) {
    loader_stats_t *s = &ctx->runtime.stats;
    if (!s->enabled) return;
    
    loader_fprintf(HOST_STDERR, "\n=== AETHER STATS SUMMARY ===\n");
    
    loader_fprintf(HOST_STDERR, "\n[Loader Timeline Statistics]\n");
    uint64_t total_startup = 0;
    for (size_t i = 0; i < s->phase_count; i++) {
        loader_fprintf(HOST_STDERR, "%-25s %.3f ms\n", s->phases[i].name, s->phases[i].duration_ns / 1000000.0);
        total_startup += s->phases[i].duration_ns;
    }
    loader_fprintf(HOST_STDERR, "----------------------------------------\n");
    loader_fprintf(HOST_STDERR, "%-25s %.3f ms\n", "Total Startup Time", total_startup / 1000000.0);
    
    loader_fprintf(HOST_STDERR, "\n[Symbol Resolution Statistics]\n");
    loader_fprintf(HOST_STDERR, "Total Lookups:      %zu\n", s->lookup_total);
    loader_fprintf(HOST_STDERR, "Successful:         %zu\n", s->lookup_success);
    loader_fprintf(HOST_STDERR, "Failed:             %zu\n", s->lookup_failed);
    loader_fprintf(HOST_STDERR, "Total Probes:       %zu\n", s->probe_total);
    loader_fprintf(HOST_STDERR, "Max Probes/Lookup:  %zu\n", s->probe_max);
    
    if (s->lookup_success > 0) {
        double avg_probes = (double)s->probe_total / (double)s->lookup_total;
        double avg_time_us = ((double)s->lookup_time_total_ns / (double)s->lookup_total) / 1000.0;
        loader_fprintf(HOST_STDERR, "Avg Probes/Lookup:  %.2f\n", avg_probes);
        loader_fprintf(HOST_STDERR, "Avg Time/Lookup:    %.3f us\n", avg_time_us);
    }
    
    if (s->gnu_hash_lookups > 0) {
        loader_fprintf(HOST_STDERR, "\n[GNU Hash Statistics]\n");
        loader_fprintf(HOST_STDERR, "Total Lookups:      %zu\n", s->gnu_hash_lookups);
        loader_fprintf(HOST_STDERR, "Bloom Rejects:      %zu (%.1f%%)\n", 
            s->gnu_hash_bloom_rejects,
            (double)s->gnu_hash_bloom_rejects / s->gnu_hash_lookups * 100.0);
        
        size_t bucket_walks = s->gnu_hash_lookups - s->gnu_hash_bloom_rejects;
        if (bucket_walks > 0) {
            loader_fprintf(HOST_STDERR, "Avg Bucket Probes:  %.2f\n", 
                (double)s->gnu_hash_probes / bucket_walks);
            loader_fprintf(HOST_STDERR, "Max Bucket Probes:  %zu\n", s->gnu_hash_max_probes);
        }
    }
    
    if (s->heatmap_count > 0) {
        loader_fprintf(HOST_STDERR, "\n[Symbol Heatmap (Top 10)]\n");
        
        loader_insertion_sort(s->heatmap, s->heatmap_count, sizeof(struct heat_entry), heat_cmp);
        
        size_t limit = s->heatmap_count > 10 ? 10 : s->heatmap_count;
        for (size_t i = 0; i < limit; i++) {
            loader_fprintf(HOST_STDERR, "%4zu : %s\n", s->heatmap[i].count, s->heatmap[i].name);
        }
    }
    
    loader_fprintf(HOST_STDERR, "\n============================\n\n");
}

uint64_t stats_get_time_ns(void) {
    return host_get_time_ns();
}
