#include "aether.h"
#include "loader_format.h"
#include "platform_api.h"
#include "loader_memory.h"
#include "loader_string.h"
#include "tls.h"
#include "debug.h"
#include "deps.h"
#include "instrumentation/instrumentation.h"
#include "boot.h"



void aether_dlfcn_init(loader_context_t *ctx);

int aether_main(loader_context_t *ctx) {
    if (ctx->runtime.boot.argc < 1) {
        loader_printf("Aether fatal: argc < 1\n");
        return 1;
    }

    const char *exec_path = ctx->runtime.boot.argv[0];
    int path_len = 0;
    while (exec_path[path_len]) path_len++;
    int slash = path_len - 1;
    while (slash >= 0 && exec_path[slash] != '/') slash--;
    
    if (slash >= 0) {
        loader_memcpy(exec_dir, exec_path, slash);
        exec_dir[slash] = '\0';
    } else {
        exec_dir[0] = '.';
        exec_dir[1] = '\0';
    }

    debug_init(ctx);
    instrumentation_init(ctx);
    aether_dlfcn_init(ctx);

    uint64_t t_start = stats_get_time_ns();

    trace_begin(ctx, "Executable Load");
    struct loaded_object *exec_obj = load_elf(ctx, exec_path);
    if (!exec_obj) {
        loader_printf("Aether fatal: load_elf failed for %s\n", exec_path);
        return 1;
    }
    trace_end(ctx, "Executable Load");
    stats_record_phase(ctx, "Load executable", stats_get_time_ns() - t_start);
    
    t_start = stats_get_time_ns();
    trace_begin(ctx, "Dependency Discovery");
    exec_obj->visibility = VIS_GLOBAL;
    load_dependencies(ctx, exec_obj); // This builds the BFS graph
    trace_end(ctx, "Dependency Discovery");
    stats_record_phase(ctx, "Dependency discovery", stats_get_time_ns() - t_start);

    t_start = stats_get_time_ns();
    trace_begin(ctx, "Graph Validation");
    if (validate_and_sort_graph(&ctx->graph) != 0) {
        loader_fprintf(HOST_STDERR, "Fatal error: Graph validation failed.\n");
        return 1;
    }
    trace_end(ctx, "Graph Validation");
    stats_record_phase(ctx, "Graph validation", stats_get_time_ns() - t_start);
    
    aether_assert(ctx->graph.state == GRAPH_READY);

    t_start = stats_get_time_ns();
    trace_begin(ctx, "TLS");
    allocate_tls_block(ctx->graph.objects, ctx->graph.object_count);
    trace_end(ctx, "TLS");
    stats_record_phase(ctx, "TLS setup", stats_get_time_ns() - t_start);

    t_start = stats_get_time_ns();
    trace_begin(ctx, "Relocations");
    for (size_t i = 0; i < ctx->graph.topological_count; i++) {
        relocate_object(ctx, ctx->graph.topological_order[i]);
    }
    trace_end(ctx, "Relocations");
    stats_record_phase(ctx, "Relocations", stats_get_time_ns() - t_start);

    t_start = stats_get_time_ns();
    trace_begin(ctx, "Constructors");
    for (size_t i = 0; i < ctx->graph.topological_count; i++) {
        initialize_object(ctx, ctx->graph.topological_order[i]);
    }
    trace_end(ctx, "Constructors");
    stats_record_phase(ctx, "Constructors", stats_get_time_ns() - t_start);

    for (size_t i = 0; i < ctx->graph.object_count; i++) {
        if (ctx->graph.objects[i]->state == OBJ_CONSTRUCTED) {
            aether_assert(ctx->graph.objects[i]->ctor_state == CTOR_DONE);
            loader_object_transition(ctx->graph.objects[i], OBJ_ACTIVE);
        }
    }

    boot_patch_auxv(&ctx->runtime.boot, exec_obj->entry, exec_obj->phdr_addr, exec_obj->phentsize, exec_obj->phnum);

    uint64_t jump_addr = exec_obj->entry;

    trace_begin(ctx, "Entry Transfer");
    trace_end(ctx, "Entry Transfer");
    instrumentation_cleanup(ctx);

    set_guest_fs();

    void *sp = ctx->runtime.boot.initial_sp;

    // Switch stack and jump
#ifdef AETHER_ARCH_X86_64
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
#else
    asm volatile (
        "mov %0, %%esp\n"
        "mov %1, %%eax\n"
        "xor %%ebx, %%ebx\n"
        "xor %%ecx, %%ecx\n"
        "xor %%edx, %%edx\n"
        "xor %%edi, %%edi\n"
        "xor %%esi, %%esi\n"
        "xor %%ebp, %%ebp\n"
        "jmp *%%eax\n"
        :
        : "r"(sp), "r"((uintptr_t)jump_addr)
        : "memory"
    );
#endif

    return 0;
}

#ifdef AETHER_PLATFORM_LINUX

void platform_bootstrap(void *sp) {
    loader_context_t ctx;
    loader_context_init(&ctx);
    boot_parse_stack(sp, &ctx.runtime.boot);

    if (ctx.runtime.boot.argc < 2) {
        host_exit(1);
    }

    // Allocate a new stack for the guest (e.g. 8 MB)
    size_t stack_size = 8 * 1024 * 1024;
    void *guest_stack_base = host_memory_map(NULL, stack_size, 3 /* PROT_READ|PROT_WRITE */, 
                                             2 | 32 /* MAP_PRIVATE|MAP_ANONYMOUS */, -1, 0);
    if (!guest_stack_base || guest_stack_base == (void*)-1) {
        host_exit(1);
    }

    uintptr_t *guest_sp = (uintptr_t *)((char *)guest_stack_base + stack_size);

    // Count elements to copy: auxv, envp, argv (minus aether itself)
    int auxv_count = 0;
    long *auxv_ptr = (long *)ctx.runtime.boot.auxv;
    while (auxv_ptr[auxv_count * 2] != 0) { // AT_NULL
        auxv_count++;
    }
    auxv_count++; // for AT_NULL

    int envp_count = 0;
    while (ctx.runtime.boot.envp[envp_count] != NULL) {
        envp_count++;
    }

    int guest_argc = ctx.runtime.boot.argc - 1;

    // Calculate total size needed on stack
    // argc (1) + argv (guest_argc + 1) + envp (envp_count + 1) + auxv (auxv_count * 2)
    int total_words = 1 + (guest_argc + 1) + (envp_count + 1) + (auxv_count * 2);
    
    // Ensure 16-byte alignment
    guest_sp -= total_words;
    guest_sp = (uintptr_t *)((uintptr_t)guest_sp & ~15UL);

    uintptr_t *ptr = guest_sp;

    // Push argc
    *ptr++ = guest_argc;

    // Push argv (skipping argv[0] which is 'aether')
    for (int i = 0; i < guest_argc; i++) {
        *ptr++ = (uintptr_t)ctx.runtime.boot.argv[i + 1];
    }
    *ptr++ = 0; // NULL terminator

    // Push envp
    for (int i = 0; i < envp_count; i++) {
        *ptr++ = (uintptr_t)ctx.runtime.boot.envp[i];
    }
    *ptr++ = 0; // NULL terminator

    // Push auxv
    for (int i = 0; i < auxv_count * 2; i++) {
        *ptr++ = (uintptr_t)auxv_ptr[i];
    }

    // Reparse the stack using the new guest_sp so ctx points to the guest stack
    boot_parse_stack(guest_sp, &ctx.runtime.boot);

    aether_main(&ctx);

    host_exit(0);
}

#endif
