#ifndef AETHER_STATS_H
#define AETHER_STATS_H

#include <stdint.h>
#include <stddef.h>

void stats_init(void);

// Lookup tracking
void stats_record_lookup(int success, size_t probes, uint64_t time_ns, const char *symbol_name);
void stats_record_gnu_hash(int bloom_reject, size_t bucket_probes);

// High-level timeline stats
void stats_record_phase(const char *phase_name, uint64_t duration_ns);

// Output
void stats_print_summary(void);

#endif // AETHER_STATS_H

// Timer helpers
uint64_t stats_get_time_ns(void);
