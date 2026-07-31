#include "instrumentation/stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int stats_enabled = 0;

// Lookup stats
static size_t lookup_total = 0;
static size_t lookup_success = 0;
static size_t lookup_failed = 0;
static size_t probe_total = 0;
static size_t probe_max = 0;
static uint64_t lookup_time_total_ns = 0;

// GNU Hash stats
static size_t gnu_hash_lookups = 0;
static size_t gnu_hash_probes = 0;
static size_t gnu_hash_max_probes = 0;
static size_t gnu_hash_bloom_rejects = 0;

// Heatmap (simple array for top symbols, or linked list)
#define MAX_HEATMAP 1024
struct heat_entry {
    char *name;
    size_t count;
};
static struct heat_entry heatmap[MAX_HEATMAP];
static size_t heatmap_count = 0;

// Phase stats
#define MAX_PHASES 16
struct phase_entry {
    char name[64];
    uint64_t duration_ns;
};
static struct phase_entry phases[MAX_PHASES];
static size_t phase_count = 0;

void stats_init(void) {
    if (getenv("AETHER_STATS")) {
        stats_enabled = 1;
    }
}

void stats_record_lookup(int success, size_t probes, uint64_t time_ns, const char *symbol_name) {
    if (!stats_enabled) return;
    
    lookup_total++;
    if (success) lookup_success++;
    else lookup_failed++;
    
    probe_total += probes;
    if (probes > probe_max) probe_max = probes;
    
    lookup_time_total_ns += time_ns;
    
    // Heatmap update
    if (symbol_name) {
        for (size_t i = 0; i < heatmap_count; i++) {
            if (strcmp(heatmap[i].name, symbol_name) == 0) {
                heatmap[i].count++;
                return;
            }
        }
        if (heatmap_count < MAX_HEATMAP) {
            heatmap[heatmap_count].name = strdup(symbol_name);
            heatmap[heatmap_count].count = 1;
            heatmap_count++;
        }
    }
}

void stats_record_gnu_hash(int bloom_reject, size_t bucket_probes) {
    if (!stats_enabled) return;
    gnu_hash_lookups++;
    if (bloom_reject) {
        gnu_hash_bloom_rejects++;
    } else {
        gnu_hash_probes += bucket_probes;
        if (bucket_probes > gnu_hash_max_probes) {
            gnu_hash_max_probes = bucket_probes;
        }
    }
}

void stats_record_phase(const char *phase_name, uint64_t duration_ns) {
    if (!stats_enabled) return;
    if (phase_count < MAX_PHASES) {
        strncpy(phases[phase_count].name, phase_name, 63);
        phases[phase_count].name[63] = '\0';
        phases[phase_count].duration_ns = duration_ns;
        phase_count++;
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

void stats_print_summary(void) {
    if (!stats_enabled) return;
    
    fprintf(stderr, "\n=== AETHER STATS SUMMARY ===\n");
    
    fprintf(stderr, "\n[Loader Timeline Statistics]\n");
    uint64_t total_startup = 0;
    for (size_t i = 0; i < phase_count; i++) {
        fprintf(stderr, "%-25s %.3f ms\n", phases[i].name, phases[i].duration_ns / 1000000.0);
        total_startup += phases[i].duration_ns;
    }
    fprintf(stderr, "%-25s %.3f ms\n", "Total startup", total_startup / 1000000.0);
    
    fprintf(stderr, "\n[Symbol Lookup Statistics]\n");
    fprintf(stderr, "Total lookups:      %zu\n", lookup_total);
    fprintf(stderr, "Successful lookups: %zu\n", lookup_success);
    fprintf(stderr, "Failed lookups:     %zu\n", lookup_failed);
    fprintf(stderr, "Average probes:     %.2f\n", lookup_total ? (double)probe_total / lookup_total : 0.0);
    fprintf(stderr, "Maximum probes:     %zu\n", probe_max);
    fprintf(stderr, "Total lookup time:  %.3f ms\n", lookup_time_total_ns / 1000000.0);

    if (gnu_hash_lookups > 0) {
        fprintf(stderr, "\n[GNU Hash Statistics]\n");
        fprintf(stderr, "Lookups:              %zu\n", gnu_hash_lookups);
        fprintf(stderr, "Average bucket probes: %.2f\n", (gnu_hash_lookups - gnu_hash_bloom_rejects) ? (double)gnu_hash_probes / (gnu_hash_lookups - gnu_hash_bloom_rejects) : 0.0);
        fprintf(stderr, "Maximum probes:       %zu\n", gnu_hash_max_probes);
        fprintf(stderr, "Bloom filter rejects: %zu\n", gnu_hash_bloom_rejects);
    }
    
    fprintf(stderr, "\n[Symbol Heat Map (Top 10)]\n");
    qsort(heatmap, heatmap_count, sizeof(struct heat_entry), heat_cmp);
    size_t limit = heatmap_count > 10 ? 10 : heatmap_count;
    for (size_t i = 0; i < limit; i++) {
        fprintf(stderr, "%-20s %zu\n", heatmap[i].name, heatmap[i].count);
    }
    fprintf(stderr, "============================\n\n");
}

#include <time.h>

uint64_t stats_get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}
