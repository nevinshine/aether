#ifndef AETHER_BOOT_H
#define AETHER_BOOT_H

#include <stdint.h>

typedef struct {
    int argc;
    char **argv;
    char **envp;
    void *auxv;
    void *initial_sp;
} loader_boot_info_t;

typedef struct {
    loader_boot_info_t boot;
} runtime_boot_t;

void boot_parse_stack(void *sp, loader_boot_info_t *boot);
void boot_patch_auxv(loader_boot_info_t *boot, uint64_t entry, uint64_t phdr, uint16_t phent, uint16_t phnum);
long boot_get_auxv(loader_boot_info_t *boot, long type);

#endif
