#!/bin/bash
source ./common.sh

echo "[Test] Stage 8A: Dynamic Loading (dlopen)"

mkdir -p programs/stage8a

cat << 'INNER_EOF' > programs/stage8a/libC.c
int libC_var = 42;
INNER_EOF

cat << 'INNER_EOF' > programs/stage8a/libB.c
extern int libC_var;
extern int (*libB_func_ptr)(void);

int libB_func() {
    return libC_var * 2;
}

__attribute__((constructor))
void init_libB() {
    libB_func_ptr = libB_func;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8a/main.c
extern void *dlopen(const char *filename, int flags);
extern int (*libB_func_ptr)(void);
int (*libB_func_ptr)(void) = 0;

void main_test(void) {
    void *handle = dlopen("programs/stage8a/libB.so", 1);
    
    long exit_code = 1;
    if (handle != 0 && libB_func_ptr != 0) {
        exit_code = libB_func_ptr(); // 84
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

build_shared programs/stage8a/libC.c programs/stage8a/libC.so ""
build_shared programs/stage8a/libB.c programs/stage8a/libB.so "-Lprograms/stage8a -lC -Wl,-rpath,programs/stage8a"

build_executable programs/stage8a/main.c programs/stage8a/test_dlopen "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage8a/test_dlopen
expect_exit 84 $?

echo "  -> PASS"
