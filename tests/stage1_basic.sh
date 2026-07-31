#!/bin/bash
source ./common.sh

echo "[Test] Stage 1: Basic Loading"

mkdir -p programs/stage1

cat << 'EOF' > programs/stage1/main.c
void _start(void) {
    __asm__ volatile(
        "mov $60, %rax\n"
        "mov $42, %rdi\n"
        "syscall\n"
    );
}
EOF

build_executable programs/stage1/main.c programs/stage1/test_basic ""

run_aether programs/stage1/test_basic
expect_exit 42 $?

echo "  -> PASS"
