#!/bin/bash
source ./common.sh

echo "[Test] Stage 8B: Dynamic Symbol Lookup (dlsym)"

mkdir -p programs/stage8b

cat << 'INNER_EOF' > programs/stage8b/lib.c
int secret_value = 42;

int compute_value(int input) {
    return input + secret_value;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8b/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);

void main_test(void) {
    void *handle = dlopen("programs/stage8b/lib.so", 1);
    long exit_code = 1;
    
    if (handle) {
        int (*compute_value)(int) = dlsym(handle, "compute_value");
        if (compute_value) {
            exit_code = compute_value(10); // 52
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

build_shared programs/stage8b/lib.c programs/stage8b/lib.so ""
build_executable programs/stage8b/main.c programs/stage8b/test_dlsym "-Wl,--export-dynamic"

AETHER_DEBUG=all run_aether programs/stage8b/test_dlsym
expect_exit 52 $?

echo "  -> PASS"
