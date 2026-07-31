#!/bin/bash
source ./common.sh

echo "[Test] Stage 2: PIE Loading"

mkdir -p programs/stage2

cat << 'EOF' > programs/stage2/main.c
int global_val = 15;

void _start(void) {
    // Read the global value using RIP-relative addressing (verifying PIE mapping)
    long exit_code = global_val;
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall\n"
        :
        : "r"(exit_code)
        : "rax", "rdi"
    );
}
EOF

build_executable programs/stage2/main.c programs/stage2/test_pie ""

run_aether programs/stage2/test_pie
expect_exit 15 $?

echo "  -> PASS"
