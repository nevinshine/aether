#include "boot.h"
#include <stddef.h>

#define AT_NULL   0
#define AT_PHDR   3
#define AT_PHENT  4
#define AT_PHNUM  5
#define AT_ENTRY  9

typedef struct {
    long a_type;
    long a_val;
} generic_auxv_t;

void boot_parse_stack(void *sp, loader_boot_info_t *boot) {
    boot->initial_sp = sp;
    long *stack_ptr = (long *)sp;
    
    boot->argc = (int)*stack_ptr;
    boot->argv = (char **)(stack_ptr + 1);
    
    boot->envp = boot->argv + boot->argc + 1;
    
    char **p = boot->envp;
    while (*p != NULL) {
        p++;
    }
    p++;
    
    boot->auxv = (void *)p;
}

void boot_patch_auxv(loader_boot_info_t *boot, uint64_t entry, uint64_t phdr, uint16_t phent, uint16_t phnum) {
    generic_auxv_t *a = (generic_auxv_t *)boot->auxv;
    while (a->a_type != AT_NULL) {
        if (a->a_type == AT_ENTRY) a->a_val = (long)entry;
        else if (a->a_type == AT_PHDR) a->a_val = (long)phdr;
        else if (a->a_type == AT_PHENT) a->a_val = (long)phent;
        else if (a->a_type == AT_PHNUM) a->a_val = (long)phnum;
        a++;
    }
}

long boot_get_auxv(loader_boot_info_t *boot, long type) {
    if (!boot || !boot->auxv) return 0;
    generic_auxv_t *a = (generic_auxv_t *)boot->auxv;
    while (a->a_type != AT_NULL) {
        if (a->a_type == type) return a->a_val;
        a++;
    }
    return 0;
}
