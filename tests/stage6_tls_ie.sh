#!/bin/bash
source ./common.sh

echo "[Test] Stage 6: Initial-Exec TLS"

mkdir -p programs/stage6

cat << 'INNER_EOF' > programs/stage6/libA.c
__thread int tls_var1 = 10;
__thread int tls_var2 = 20;
INNER_EOF

cat << 'INNER_EOF' > programs/stage6/main.c
extern __thread int tls_var1;
extern __thread int tls_var2;

void _start(void) {
    tls_var1 += 5; // 15
    tls_var2 += 12; // 32
    
    long exit_code = tls_var1 + tls_var2; // 47
    
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall\n"
        :
        : "r"(exit_code)
        : "rax", "rdi"
    );
}
INNER_EOF

build_shared programs/stage6/libA.c programs/stage6/libA.so "-ftls-model=initial-exec"
build_executable programs/stage6/main.c programs/stage6/test_tls_ie "-ftls-model=initial-exec -Lprograms/stage6 -lA -Wl,-rpath,programs/stage6"

AETHER_DEBUG=all run_aether programs/stage6/test_tls_ie
expect_exit 47 $?

# Verify that TPOFF relocations were processed
grep -q "\[TPOFF64\]" .test_stderr || grep -q "\[TPOFF32\]" .test_stderr
if [ $? -ne 0 ]; then
    echo "FAIL: No TPOFF relocations found!"
    exit 1
fi

echo "  -> PASS"
