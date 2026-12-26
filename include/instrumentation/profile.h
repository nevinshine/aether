#ifndef AETHER_PROFILE_H
#define AETHER_PROFILE_H

#include <stdint.h>
#include <stddef.h>

struct reloc_stat {
    size_t count;
    uint64_t total_ns;
    uint64_t max_ns;
};

#define MAX_RELOC_TYPES 64

typedef struct {
    int enabled;
    struct reloc_stat relocs[MAX_RELOC_TYPES];
    uint64_t current_reloc_start;
} loader_profile_t;

struct loader_context;

void profile_init(struct loader_context *ctx);
void profile_reloc_start(struct loader_context *ctx);
void profile_reloc_end(struct loader_context *ctx, int type);
void profile_print_summary(struct loader_context *ctx);

#endif // AETHER_PROFILE_H
