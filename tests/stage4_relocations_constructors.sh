#!/bin/bash
source ./common.sh

echo "[Test] Stage 4: Relocations & Constructors"

mkdir -p programs/stage4

cat << 'EOF' > programs/stage4/libA.c
int shared_var = 10;

__attribute__((constructor))
void init_libA(void) {
    shared_var += 5; // Should become 15
}
EOF

cat << 'EOF' > programs/stage4/main.c
extern int shared_var; // Uses GLOB_DAT / COPY relocation

__attribute__((constructor))
void init_main(void) {
    shared_var += 10; // Should become 25
}

void _start(void) {
    long exit_code = shared_var;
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

build_shared programs/stage4/libA.c programs/stage4/libA.so ""
build_executable programs/stage4/main.c programs/stage4/test_relocs "-Lprograms/stage4 -lA -Wl,-rpath,programs/stage4"

# Force eager binding to test standard relocations
export LD_BIND_NOW=1
run_aether programs/stage4/test_relocs
expect_exit 25 $?
unset LD_BIND_NOW

echo "  -> PASS"
