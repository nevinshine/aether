#!/bin/bash
source ./common.sh

echo "[Test] Stage 5: Lazy Binding"

mkdir -p programs/stage5

cat << 'EOF' > programs/stage5/libA.c
int lazy_func(int a, int b) {
    return a * b; // 7 * 6 = 42
}
EOF

cat << 'EOF' > programs/stage5/main.c
extern int lazy_func(int a, int b);

void _start(void) {
    long exit_code = lazy_func(7, 6);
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

build_shared programs/stage5/libA.c programs/stage5/libA.so ""
build_executable programs/stage5/main.c programs/stage5/test_lazy "-Lprograms/stage5 -lA -Wl,-rpath,programs/stage5"

run_aether programs/stage5/test_lazy
expect_exit 42 $?

# Verify that lazy resolution actually happened
grep -q "\[LAZY\] Resolved lazy_func" .test_stdout
if [ $? -ne 0 ]; then
    echo "FAIL: lazy_func was not lazily resolved!"
    exit 1
fi

echo "  -> PASS"
