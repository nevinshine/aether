#!/bin/bash
source ./common.sh

echo "[Test] Stage 8: Recursive Dependencies"

mkdir -p programs/stage8_rec

cat << 'INNER_EOF' > programs/stage8_rec/libC.c
#include <stdio.h>
int log_array[10];
int log_idx = 0;

__attribute__((constructor))
void init_C() {
    log_array[log_idx++] = 3; // C
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_rec/libB.c
extern int log_array[];
extern int log_idx;

__attribute__((constructor))
void init_B() {
    log_array[log_idx++] = 2; // B
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_rec/libA.c
extern int log_array[];
extern int log_idx;

__attribute__((constructor))
void init_A() {
    log_array[log_idx++] = 1; // A
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_rec/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);

void main_test(void) {
    long exit_code = 1;
    
    // Load A, which depends on B, which depends on C.
    // The load graph: A -> B -> C.
    // The constructors MUST run: C, then B, then A.
    // Thus log_array should be [3, 2, 1].
    void *h = dlopen("programs/stage8_rec/libA.so", 1);
    
    if (h) {
        int *log_idx = dlsym(h, "log_idx");
        int *log_array = dlsym(h, "log_array");
        
        if (log_idx && log_array && *log_idx == 3) {
            if (log_array[0] == 3 && log_array[1] == 2 && log_array[2] == 1) {
                // Correct DFS constructor order!
                dlclose(h);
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

build_shared programs/stage8_rec/libC.c programs/stage8_rec/libC.so ""
build_shared programs/stage8_rec/libB.c programs/stage8_rec/libB.so "-Lprograms/stage8_rec -lC -Wl,-rpath,programs/stage8_rec"
build_shared programs/stage8_rec/libA.c programs/stage8_rec/libA.so "-Lprograms/stage8_rec -lB -Wl,-rpath,programs/stage8_rec"

build_executable programs/stage8_rec/main.c programs/stage8_rec/test_rec "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage8_rec/test_rec
expect_exit 42 $?

echo "  -> PASS"
