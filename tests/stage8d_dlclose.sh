#!/bin/bash
source ./common.sh

echo "[Test] Stage 8D: dlopen -> dlclose -> dlopen"

mkdir -p programs/stage8d

cat << 'INNER_EOF' > programs/stage8d/lib_stress.c
int run_count = 0;

__attribute__((constructor))
void my_init() {
    run_count++;
}

int get_run_count() {
    return run_count;
}
INNER_EOF

cat << 'INNER_EOF' > programs/stage8d/main.c
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dlclose(void *handle);

void main_test(void) {
    long exit_code = 1;
    
    // Load once
    void *h1 = dlopen("programs/stage8d/lib_stress.so", 1);
    if (h1) {
        int (*get_run_count)() = dlsym(h1, "get_run_count");
        if (get_run_count && get_run_count() == 1) {
            
            // Unload
            dlclose(h1);
            
            // Load again
            void *h2 = dlopen("programs/stage8d/lib_stress.so", 1);
            if (h2) {
                // Because we postponed munmap, the memory mapping is reused, BUT load_elf() maps a NEW copy 
                // since find_object_by_name skips OBJ_UNLOADED.
                // Wait, find_object_by_name skips it, so load_elf maps it AGAIN.
                // This means the data segment is fresh, and constructor runs again!
                // Thus get_run_count() should STILL be 1 (fresh data segment).
                
                int (*get_run_count_2)() = dlsym(h2, "get_run_count");
                if (get_run_count_2 && get_run_count_2() == 1) {
                    exit_code = 42;
                }
            }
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

build_shared programs/stage8d/lib_stress.c programs/stage8d/lib_stress.so ""
build_executable programs/stage8d/main.c programs/stage8d/test_dlclose "-Wl,--export-dynamic"

run_aether programs/stage8d/test_dlclose
expect_exit 42 $?

echo "  -> PASS"
