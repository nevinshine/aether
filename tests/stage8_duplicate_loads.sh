#!/bin/bash
source ./common.sh

echo "[Test] Stage 8: Duplicate Loads"

mkdir -p programs/stage8_dup

cat << 'INNER_EOF' > programs/stage8_dup/libC.c
#include <stdio.h>
int libC_init_count = 0;

__attribute__((constructor))
void init_libC() {
    libC_init_count++;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_dup/libA.c
extern int libC_init_count;
int get_countA() { return libC_init_count; }
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_dup/libB.c
extern int libC_init_count;
int get_countB() { return libC_init_count; }
INNER_EOF

cat << 'INNER_EOF' > programs/stage8_dup/main.c
extern void *dlopen(const char *filename, int flags);

void main_test(void) {
    void *handleA = dlopen("programs/stage8_dup/libA.so", 1);
    void *handleB = dlopen("programs/stage8_dup/libB.so", 1);
    
    // We expect both handleA and handleB to be successfully loaded.
    // If refcounting works, libC was only loaded ONCE and initialized ONCE.
    // We don't have dlsym yet to dynamically call get_countA, so we'll just test that dlopen didn't crash.
    // We will expand this test in 8C to test dlclose and refcounting more rigorously.
    
    long exit_code = 1;
    if (handleA != 0 && handleB != 0) {
        exit_code = 25;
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

build_shared programs/stage8_dup/libC.c programs/stage8_dup/libC.so ""
build_shared programs/stage8_dup/libA.c programs/stage8_dup/libA.so "-Lprograms/stage8_dup -lC -Wl,-rpath,programs/stage8_dup"
build_shared programs/stage8_dup/libB.c programs/stage8_dup/libB.so "-Lprograms/stage8_dup -lC -Wl,-rpath,programs/stage8_dup"

build_executable programs/stage8_dup/main.c programs/stage8_dup/test_dup "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage8_dup/test_dup
expect_exit 25 $?

echo "  -> PASS"
