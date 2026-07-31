#!/bin/bash
source ./common.sh

echo "[Test] Stage 7: General Dynamic TLS"

mkdir -p programs/stage7

cat << 'EOF' > programs/stage7/libA.c
__thread int libA_tls_var = 100;
int get_libA_tls(void) {
    return libA_tls_var;
}
EOF

cat << 'EOF' > programs/stage7/main.c
extern int get_libA_tls(void);
__thread int main_tls_var = 50;

void _start(void) {
    int valA = get_libA_tls();
    long exit_code = (valA == 100 && main_tls_var == 50) ? 0 : 1;
    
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

build_shared programs/stage7/libA.c programs/stage7/libA.so "-ftls-model=global-dynamic -mtls-dialect=gnu"
build_executable programs/stage7/main.c programs/stage7/test_tls_gd "-ftls-model=global-dynamic -mtls-dialect=gnu -Lprograms/stage7 -lA -Wl,-rpath,programs/stage7"

AETHER_DEBUG=all run_aether programs/stage7/test_tls_gd
expect_exit 0 $?

# Verify DTPMOD / DTPOFF and intercepts occurred
grep -q "\[DTPMOD64\]" .test_stderr
if [ $? -ne 0 ]; then
    echo "FAIL: No DTPMOD64 relocations found!"
    exit 1
fi

grep -q "\[LAZY\] Resolved __tls_get_addr" .test_stderr
if [ $? -ne 0 ]; then
    echo "FAIL: __tls_get_addr was not intercepted via lazy binding!"
    exit 1
fi

echo "  -> PASS"
