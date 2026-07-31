#include "aether.h"
#include "tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libgen.h>
#include <unistd.h>
#include <sys/mman.h>
#include "debug.h"
#include "instrumentation/instrumentation.h"
#include <limits.h>

int main(int argc, char **argv) {
    // Disable stdout buffering so prints from the lazy binding trampoline 
    // aren't lost if the guest executable exits via a raw syscall (e.g. in tests)
    setvbuf(stdout, NULL, _IONBF, 0);

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <executable>\n", argv[0]);
        return 1;
    }

    char *exec_path = strdup(argv[1]);
    char *dir = dirname(exec_path);
    strncpy(exec_dir, dir, PATH_MAX);
    free(exec_path);

    debug_init();
    instrumentation_init();

    printf("Executable:\n  %s\n\n", argv[1]);

    uint64_t t_start = stats_get_time_ns();

    trace_begin("Executable Load");
    struct loaded_object *exec_obj = load_elf(argv[1]);
    if (!exec_obj) {
        return 1;
    }
    trace_end("Executable Load");
    stats_record_phase("Load executable", stats_get_time_ns() - t_start);
    
    t_start = stats_get_time_ns();
    trace_begin("Dependency Discovery");
    exec_obj->visibility = VIS_GLOBAL;
    load_dependencies(exec_obj);
    trace_end("Dependency Discovery");
    stats_record_phase("Dependency discovery", stats_get_time_ns() - t_start);

    printf("\nLoaded objects:\n");
    print_tree(exec_obj, 0);

    t_start = stats_get_time_ns();
    trace_begin("TLS");
    allocate_tls_block(ctx.objects, ctx.object_count);
    trace_end("TLS");
    stats_record_phase("TLS setup", stats_get_time_ns() - t_start);

    printf("\nRelocating objects...\n");
    t_start = stats_get_time_ns();
    trace_begin("Relocations");
    for (size_t i = 0; i < ctx.object_count; i++) {
        relocate_object(ctx.objects[i]);
    }
    trace_end("Relocations");
    stats_record_phase("Relocations", stats_get_time_ns() - t_start);
    printf("\n");

    printf("Initializing objects...\n");
    t_start = stats_get_time_ns();
    trace_begin("Constructors");
    initialize_object(exec_obj);
    trace_end("Constructors");
    stats_record_phase("Constructors", stats_get_time_ns() - t_start);

    // Set up the stack and jump to entry
    #ifndef MAP_STACK
    #define MAP_STACK 0
    #endif
    size_t stack_size = 2 * 1024 * 1024;
    void *stack_base = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, 
                            MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
    if (stack_base == MAP_FAILED) {
        perror("mmap stack");
        return 1;
    }

    uint64_t *sp = (uint64_t *)((char *)stack_base + stack_size);

    #define PUSH(val) do { sp--; *sp = (uint64_t)(val); } while(0)

    char *str_ptr = (char *)sp;

    // Push AT_RANDOM bytes (16 bytes)
    str_ptr -= 16;
    char *random_bytes = str_ptr;
    for (int i = 0; i < 16; i++) random_bytes[i] = i;

    // Push environment string
    const char *env_str = "USER=tiny";
    str_ptr -= strlen(env_str) + 1;
    strcpy(str_ptr, env_str);
    char *envp_0 = str_ptr;

    // Push arg string
    const char *arg_str = argv[1];
    str_ptr -= strlen(arg_str) + 1;
    strcpy(str_ptr, arg_str);
    char *argv_0 = str_ptr;

    // Align stack pointer to 16 bytes
    sp = (uint64_t *)((uint64_t)str_ptr & ~15UL);

    // Build the Initial Process Stack
    int num_items = (2 * ctx.object_count) + 2 + 2 + 1;
    if (num_items % 2 != 0) {
        PUSH(0); // alignment padding
    }

    // Auxv
    PUSH(0); PUSH(AT_NULL);
    PUSH(argv_0); PUSH(AT_EXECFN);
    PUSH(getuid()); PUSH(AT_UID);
    PUSH(geteuid()); PUSH(AT_EUID);
    PUSH(getgid()); PUSH(AT_GID);
    PUSH(getegid()); PUSH(AT_EGID);
    PUSH(0); PUSH(AT_SECURE);
    PUSH(random_bytes); PUSH(AT_RANDOM);
    PUSH(PAGE_SIZE); PUSH(AT_PAGESZ);
    PUSH(exec_obj->phnum); PUSH(AT_PHNUM);
    PUSH(exec_obj->ehdr.e_phentsize); PUSH(AT_PHENT);
    PUSH(exec_obj->phdr_addr); PUSH(AT_PHDR);

    // envp
    PUSH(0);
    PUSH(envp_0);

    // argv
    PUSH(0);
    PUSH(argv_0);

    // argc
    PUSH(1);

    uint64_t jump_addr = exec_obj->entry;
    printf("Jumping to executable entry point: 0x%lx\n", jump_addr);
    fflush(stdout);

    trace_begin("Entry Transfer");
    trace_end("Entry Transfer");
    instrumentation_cleanup();

    set_guest_fs();

    // Switch stack and jump
    asm volatile (
        "mov %0, %%rsp\n"
        "mov %1, %%r15\n"
        "xor %%rax, %%rax\n"
        "xor %%rbx, %%rbx\n"
        "xor %%rcx, %%rcx\n"
        "xor %%rdx, %%rdx\n"
        "xor %%rdi, %%rdi\n"
        "xor %%rsi, %%rsi\n"
        "xor %%rbp, %%rbp\n"
        "xor %%r8, %%r8\n"
        "xor %%r9, %%r9\n"
        "xor %%r10, %%r10\n"
        "xor %%r11, %%r11\n"
        "xor %%r12, %%r12\n"
        "xor %%r13, %%r13\n"
        "xor %%r14, %%r14\n"
        "jmp *%%r15\n"
        :
        : "r"(sp), "r"(jump_addr)
        : "memory"
    );

    return 0;
}
