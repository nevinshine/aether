#!/bin/bash
source ./common.sh

echo "[Test] Stage 9A: Proper Unloading"

mkdir -p programs/stage9a

cat << 'INNER_EOF' > programs/stage9a/lib_unload.c
#include <stdio.h>

__attribute__((constructor))
void my_init() {
    // printf("lib_unload init\n");
}

__attribute__((destructor))
void my_fini() {
    // printf("lib_unload fini\n");
}

int do_something() {
    return 42;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage9a/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);

void main_test(void) {
    long exit_code = 1;
    
    // Load once
    void *h1 = dlopen("programs/stage9a/lib_unload.so", 1);
    if (h1) {
        int (*do_something)() = dlsym(h1, "do_something");
        if (do_something && do_something() == 42) {
            dlclose(h1);
            // Test stale handle rejection
            if (dlclose(h1) == -1) {
                void *h2 = dlopen("programs/stage9a/lib_unload.so", 1);
                if (h2) {
                    int (*do_something2)() = dlsym(h2, "do_something");
                    if (do_something2 && do_something2() == 42) {
                        exit_code = 42;
                    }
                }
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

build_shared programs/stage9a/lib_unload.c programs/stage9a/lib_unload.so ""
build_executable programs/stage9a/main.c programs/stage9a/test_unload "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage9a/test_unload
expect_exit 42 $?

echo "  -> PASS"
