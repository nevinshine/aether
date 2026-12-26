#ifndef AETHER_STATS_H
#define AETHER_STATS_H

#include <stdint.h>
#include <stddef.h>

#define MAX_HEATMAP 1024
#define MAX_PHASES 16

struct heat_entry {
    char *name;
    size_t count;
};

struct phase_entry {
    char name[64];
    uint64_t duration_ns;
};

typedef struct {
    int enabled;
    size_t lookup_total;
    size_t lookup_success;
    size_t lookup_failed;
    size_t probe_total;
    size_t probe_max;
    uint64_t lookup_time_total_ns;

    size_t gnu_hash_lookups;
    size_t gnu_hash_probes;
    size_t gnu_hash_max_probes;
    size_t gnu_hash_bloom_rejects;

    struct heat_entry heatmap[MAX_HEATMAP];
    size_t heatmap_count;

    struct phase_entry phases[MAX_PHASES];
    size_t phase_count;
} loader_stats_t;

struct loader_context;

void stats_init(struct loader_context *ctx);
void stats_record_lookup(struct loader_context *ctx, int success, size_t probes, uint64_t time_ns, const char *symbol_name);
void stats_record_gnu_hash(struct loader_context *ctx, int bloom_reject, size_t bucket_probes);
void stats_record_phase(struct loader_context *ctx, const char *phase_name, uint64_t duration_ns);
void stats_print_summary(struct loader_context *ctx);
uint64_t stats_get_time_ns(void);

#endif // AETHER_STATS_H
