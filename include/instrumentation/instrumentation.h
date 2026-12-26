#ifndef AETHER_INSTRUMENTATION_H
#define AETHER_INSTRUMENTATION_H

#include "instrumentation/trace.h"
#include "instrumentation/stats.h"
#include "instrumentation/profile.h"
#include "instrumentation/graph.h"

void instrumentation_init(loader_context_t *ctx);
void instrumentation_cleanup(loader_context_t *ctx);

#endif // AETHER_INSTRUMENTATION_H
