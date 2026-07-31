#ifndef AETHER_PROFILE_H
#define AETHER_PROFILE_H

#include <stdint.h>

void profile_init(void);
void profile_reloc_start(void);
void profile_reloc_end(int type);
void profile_print_summary(void);

#endif // AETHER_PROFILE_H
