#!/bin/bash
source ./common.sh

echo "[Test] Stage 9: Stress Tests"

mkdir -p programs/stage9_stress

cat << 'INNER_EOF' > programs/stage9_stress/libC.c
int libC_val = 300;
INNER_EOF

cat << 'INNER_EOF' > programs/stage9_stress/libB.c
int libB_val = 200;
INNER_EOF

cat << 'INNER_EOF' > programs/stage9_stress/libA.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);
#define RTLD_LOCAL  0
#define RTLD_GLOBAL 0x100
int libA_val = 100;
void *libC_handle = 0;
void init_libA(void) {
    libC_handle = dlopen("programs/stage9_stress/libC.so", RTLD_LOCAL);
}
void fini_libA(void) {
    if (libC_handle) dlclose(libC_handle);
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage9_stress/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);
#define RTLD_LOCAL  0
#define RTLD_GLOBAL 0x100

void main_test(void) {
    long exit_code = 1;
    void *hA = dlopen("programs/stage9_stress/libA.so", RTLD_GLOBAL);
    void *hB = dlopen("programs/stage9_stress/libB.so", RTLD_LOCAL);
    
    if (hA && hB) {
        void (*init_libA)(void) = dlsym(hA, "init_libA");
        if (init_libA) init_libA();
        
        int *valA = dlsym(hA, "libA_val");
        int *valB = dlsym(hB, "libB_val");
        
        if (valA && valB && *valA == 100 && *valB == 200) {
            void (*fini_libA)(void) = dlsym(hA, "fini_libA");
            if (fini_libA) fini_libA();
            
            dlclose(hA);
            dlclose(hB);
            
            exit_code = 42;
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

build_shared programs/stage9_stress/libC.c programs/stage9_stress/libC.so ""
build_shared programs/stage9_stress/libB.c programs/stage9_stress/libB.so ""
build_shared programs/stage9_stress/libA.c programs/stage9_stress/libA.so ""
build_executable programs/stage9_stress/main.c programs/stage9_stress/test_stress "-Wl,--export-dynamic"

run_aether programs/stage9_stress/test_stress
expect_exit 42 $?

echo "  -> PASS"
