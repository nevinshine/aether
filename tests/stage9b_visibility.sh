#!/bin/bash
source ./common.sh

echo "[Test] Stage 9B: Symbol Visibility"

mkdir -p programs/stage9b

cat << 'INNER_EOF' > programs/stage9b/lib_local.c
int local_value = 100;
int get_local() { return local_value; }
INNER_EOF

cat << 'INNER_EOF' > programs/stage9b/lib_global.c
int global_value = 200;
int get_global() { return global_value; }
INNER_EOF

cat << 'INNER_EOF' > programs/stage9b/main.c
#include <stddef.h>

extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);

// From aether/tiny-loader/src/dlfcn.c
#define RTLD_LOCAL  0
#define RTLD_GLOBAL 0x100

void main_test(void) {
    long exit_code = 1;
    
    // Load one with LOCAL
    void *h_local = dlopen("programs/stage9b/lib_local.so", RTLD_LOCAL);
    
    // Load one with GLOBAL
    void *h_global = dlopen("programs/stage9b/lib_global.so", RTLD_GLOBAL);
    
    if (h_local && h_global) {
        // Test 1: dlsym on the handles should work for both
        int *plv = dlsym(h_local, "local_value");
        int *pgv = dlsym(h_global, "global_value");
        
        if (plv && pgv && *plv == 100 && *pgv == 200) {
            // Test 2: RTLD_DEFAULT dlsym simulation
            int *global_def = dlsym(NULL, "global_value");
            int *local_def = dlsym(NULL, "local_value");
            
            if (global_def && !local_def) {
                exit_code = 42;
            }
        }
    }
    
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall\n"
        :
        : "r"(exit_code)
        : "rax", "rdi"
    );
}

__asm__(
".global _start\n"
"_start:\n"
"    and $-16, %rsp\n"
"    call main_test\n"
);
INNER_EOF

build_shared programs/stage9b/lib_local.c programs/stage9b/lib_local.so ""
build_shared programs/stage9b/lib_global.c programs/stage9b/lib_global.so ""
build_executable programs/stage9b/main.c programs/stage9b/test_visibility "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage9b/test_visibility
expect_exit 42 $?

echo "  -> PASS"
