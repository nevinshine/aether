
#include "platform_api.h"
#include "aether.h"
#include <stdint.h>
#include "syscall.h"

const platform_caps_t platform_caps = {
    .has_mmap = true,
    .has_mprotect = true,
    .has_tls = false,
    .has_env = false,
    .has_shared_objects = false,
    .has_exec_protection = false
};

void host_init(void) {
}

int host_file_open(const char *path, int flags, int mode) {
    (void)mode; 
    return atlas_syscall2(SYS_OPEN, (uint32_t)path, (uint32_t)flags);
}

ssize_t host_file_read(int fd, void *buf, size_t count) {
    return atlas_syscall3(SYS_READ, (uint32_t)fd, (uint32_t)buf, (uint32_t)count);
}

ssize_t host_file_write(int fd, const void *buf, size_t count) {
    return atlas_syscall3(SYS_WRITE, (uint32_t)fd, (uint32_t)buf, (uint32_t)count);
}

int host_file_close(int fd) {
    return atlas_syscall1(SYS_CLOSE, (uint32_t)fd);
}

off_t host_file_seek(int fd, off_t offset, int whence) {
    return atlas_syscall3(SYS_LSEEK, (uint32_t)fd, (uint32_t)offset, (uint32_t)whence);
}

void *host_memory_map(void *addr, size_t length, int prot, int flags, int fd, off_t offset) {
    int32_t ret = atlas_syscall6(SYS_MMAP, (uint32_t)addr, (uint32_t)length, (uint32_t)prot, (uint32_t)flags, (uint32_t)fd, (uint32_t)offset);
    if ((uint32_t)ret > (uint32_t)-4096) return (void *)-1;
    return (void *)ret;
}

int host_memory_protect(void *addr, size_t len, int prot) {
    return atlas_syscall3(SYS_MPROTECT, (uint32_t)addr, (uint32_t)len, (uint32_t)prot);
}

int host_memory_unmap(void *addr, size_t len) {
    return atlas_syscall2(SYS_MUNMAP, (uint32_t)addr, (uint32_t)len);
}

int host_set_tls_base(void *base) {
    (void)base;
    return -1;
}

int host_get_tls_base(void **base) {
    if (base) *base = NULL;
    return -1;
}



static int atlas_strncmp(const char *s1, const char *s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i]) return (unsigned char)s1[i] - (unsigned char)s2[i];
        if (s1[i] == '\0') return 0;
    }
    return 0;
}

char *host_getenv(struct loader_context *ctx, const char *name) {
    if (!ctx || !ctx->runtime.boot.envp || !name) return NULL;
    size_t name_len = 0;
    while (name[name_len]) name_len++;

    char **envp = ctx->runtime.boot.envp;
    while (*envp) {
        if (atlas_strncmp(*envp, name, name_len) == 0 && (*envp)[name_len] == '=') {
            return (*envp) + name_len + 1;
        }
        envp++;
    }
    return NULL;
}
_Noreturn void host_exit(int status) {
    atlas_syscall1(SYS_EXIT, (uint32_t)status);
    while (1) {
        __asm__ volatile("hlt");
    }
}


extern int aether_main(loader_context_t *ctx);

void atlas_entry(uint32_t *stack_ptr) {
    loader_context_t *ctx = (loader_context_t *)host_memory_map(NULL, sizeof(loader_context_t), 3 /* PROT_READ|PROT_WRITE */, 2 | 32 /* MAP_PRIVATE|MAP_ANONYMOUS */, -1, 0);
    if (ctx == (void *)-1 || ctx == NULL) {
        host_file_write(1, "Aether fatal: ctx mmap failed\n", 30);
        host_exit(1);
    }

    loader_context_init(ctx);
    
    // Parse stack to initialize ctx->runtime.boot
    boot_parse_stack(stack_ptr, &ctx->runtime.boot);
    
    aether_main(ctx);
    
    host_exit(0);
}
uint64_t host_get_time_ns(void) {
    return 0;
}
int host_getpid(void) {
    return 1;
}
