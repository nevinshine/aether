#!/bin/bash
source ./common.sh

echo "[Test] Stage 8C: Refcounting & dlclose"

mkdir -p programs/stage8c

cat << 'INNER_EOF' > programs/stage8c/lib_ref.c
#include <stdio.h>
int constructor_runs = 0;
int destructor_runs = 0;

__attribute__((constructor))
void my_init() {
    constructor_runs++;
}

__attribute__((destructor))
void my_fini() {
    destructor_runs++;
}

int get_runs(int type) {
    if (type == 0) return constructor_runs;
    return destructor_runs;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8c/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);

void main_test(void) {
    long exit_code = 1;
    
    // Load once
    void *h1 = dlopen("programs/stage8c/lib_ref.so", 1);
    // Load twice
    void *h2 = dlopen("programs/stage8c/lib_ref.so", 1);
    
    if (h1 && h2 && h1 == h2) {
        int (*get_runs)(int) = dlsym(h1, "get_runs");
        if (get_runs) {
            int c_runs = get_runs(0);
            int d_runs = get_runs(1);
            // Constructor should have run exactly once!
            if (c_runs == 1 && d_runs == 0) {
                // Close once
                dlclose(h1);
                
                // Destructor should still be 0 (refcount is 1)
                d_runs = get_runs(1);
                if (d_runs == 0) {
                    // Close second time
                    dlclose(h2);
                    
                    // We can't safely call get_runs anymore because it's theoretically unloaded.
                    // But we can just test that we made it here.
                    exit_code = 100;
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

build_shared programs/stage8c/lib_ref.c programs/stage8c/lib_ref.so ""
build_executable programs/stage8c/main.c programs/stage8c/test_refcount "-Wl,--export-dynamic"

run_aether programs/stage8c/test_refcount
expect_exit 100 $?

echo "  -> PASS"
