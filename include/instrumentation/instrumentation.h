#ifndef AETHER_INSTRUMENTATION_H
#define AETHER_INSTRUMENTATION_H

#include "instrumentation/trace.h"
#include "instrumentation/stats.h"
#include "instrumentation/profile.h"
#include "instrumentation/graph.h"

void instrumentation_init(void);
void instrumentation_cleanup(void);

#endif // AETHER_INSTRUMENTATION_H
