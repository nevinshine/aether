#include "instrumentation/profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int profile_enabled = 0;

static uint64_t get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

struct reloc_stat {
    size_t count;
    uint64_t total_ns;
    uint64_t max_ns;
};

// Max relocation type we care about (usually < 40 for x86_64)
#define MAX_RELOC_TYPES 64
static struct reloc_stat relocs[MAX_RELOC_TYPES];
static uint64_t current_reloc_start = 0;

void profile_init(void) {
    if (getenv("AETHER_STATS")) {
        profile_enabled = 1;
    }
}

void profile_reloc_start(void) {
    if (!profile_enabled) return;
    current_reloc_start = get_time_ns();
}

void profile_reloc_end(int type) {
    if (!profile_enabled) return;
    uint64_t end = get_time_ns();
    uint64_t duration = end - current_reloc_start;
    
    if (type >= 0 && type < MAX_RELOC_TYPES) {
        relocs[type].count++;
        relocs[type].total_ns += duration;
        if (duration > relocs[type].max_ns) {
            relocs[type].max_ns = duration;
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

void profile_print_summary(void) {
    if (!profile_enabled) return;
    
    fprintf(stderr, "\n[Relocation Profiling]\n");
    fprintf(stderr, "%-15s %-10s %-15s %-15s %-15s\n", "Type", "Count", "Total (us)", "Avg (us)", "Max (us)");
    for (int i = 0; i < MAX_RELOC_TYPES; i++) {
        if (relocs[i].count > 0) {
            fprintf(stderr, "%-15s %-10zu %-15.3f %-15.3f %-15.3f\n",
                get_reloc_name(i),
                relocs[i].count,
                relocs[i].total_ns / 1000.0,
                (relocs[i].total_ns / (double)relocs[i].count) / 1000.0,
                relocs[i].max_ns / 1000.0);
        }
    }
}
