#!/bin/bash
source ./common.sh

echo "[Test] Stage 3: Dependencies"

mkdir -p programs/stage3

cat << 'EOF' > programs/stage3/libB.c
int libB_val(void) {
    return 10;
}
EOF

cat << 'EOF' > programs/stage3/libA.c
extern int libB_val(void);
int libA_val(void) {
    return libB_val() + 20;
}
EOF

cat << 'EOF' > programs/stage3/main.c
extern int libA_val(void);

void _start(void) {
    long exit_code = libA_val();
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

build_shared programs/stage3/libB.c programs/stage3/libB.so ""
build_shared programs/stage3/libA.c programs/stage3/libA.so "-Lprograms/stage3 -lB -Wl,-rpath,programs/stage3"
build_executable programs/stage3/main.c programs/stage3/test_deps "-Lprograms/stage3 -lA -Wl,-rpath,programs/stage3"

run_aether programs/stage3/test_deps
expect_exit 30 $?

echo "  -> PASS"
