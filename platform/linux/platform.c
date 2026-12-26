#include "config.h"
#include "platform_api.h"
#include "syscall_common.h"
#include "loader_context.h"

// Define NULL if not defined
#ifndef NULL
#define NULL ((void*)0)
#endif

const platform_caps_t platform_caps = {
    .has_mmap = true,
    .has_mprotect = true,
    .has_tls = true,
    .has_env = true,
    .has_shared_objects = true,
    .has_exec_protection = true,
    .has_clock = true
};

void host_init(void) {
    // Nothing special needed for Linux
}

int host_file_open(const char *path, int flags, int mode) {
    long ret = syscall3(SYS_open, (long)path, (long)flags, (long)mode);
    return (int)ret;
}

ssize_t host_file_read(int fd, void *buf, size_t count) {
    long ret = syscall3(SYS_read, (long)fd, (long)buf, (long)count);
    return (ssize_t)ret;
}

ssize_t host_file_write(int fd, const void *buf, size_t count) {
    long ret = syscall3(SYS_write, (long)fd, (long)buf, (long)count);
    return (ssize_t)ret;
}

off_t host_file_seek(int fd, off_t offset, int whence) {
    // Note: on i386 Linux, lseek syscall is 19 (SYS_lseek)
#if defined(AETHER_ARCH_I386)
    #define SYS_lseek 19
#else
    #define SYS_lseek 8
#endif
    long ret = syscall3(SYS_lseek, (long)fd, (long)offset, (long)whence);
    return (off_t)ret;
}

int host_file_close(int fd) {
    long ret = syscall1(SYS_close, (long)fd);
    return (int)ret;
}

void *host_memory_map(void *addr, size_t length, int prot, int flags, int fd, off_t offset) {
#ifdef AETHER_ARCH_I386
    // SYS_mmap2 uses offset in pages (4096 bytes)
    long page_offset = offset / 4096;
    long ret = syscall6(SYS_mmap, (long)addr, (long)length, (long)prot, (long)flags, (long)fd, page_offset);
#else
    long ret = syscall6(SYS_mmap, (long)addr, (long)length, (long)prot, (long)flags, (long)fd, (long)offset);
#endif
    // If ret is a small negative number, it's an error. MAP_FAILED is typically -1.
    if ((unsigned long)ret > (unsigned long)-4096) {
        return (void*)-1;
    }
    return (void *)ret;
}

int host_memory_protect(void *addr, size_t len, int prot) {
    long ret = syscall3(SYS_mprotect, (long)addr, (long)len, (long)prot);
    return (int)ret;
}

int host_memory_unmap(void *addr, size_t len) {
    long ret = syscall2(SYS_munmap, (long)addr, (long)len);
    return (int)ret;
}

_Noreturn void host_exit(int status) {
    syscall1(SYS_exit, (long)status);
    while (1) {} // Unreachable
}

#ifdef AETHER_ARCH_X86_64
int host_set_tls_base(void *base) {
    return (int)syscall2(SYS_arch_prctl, 0x1002 /* ARCH_SET_FS */, (long)base);
}

int host_get_tls_base(void **base) {
    return (int)syscall2(SYS_arch_prctl, 0x1003 /* ARCH_GET_FS */, (long)base);
}
#elif defined(AETHER_ARCH_I386)
struct user_desc {
    unsigned int  entry_number;
    unsigned int  base_addr;
    unsigned int  limit;
    unsigned int  seg_32bit:1;
    unsigned int  contents:2;
    unsigned int  read_exec_only:1;
    unsigned int  limit_in_pages:1;
    unsigned int  seg_not_present:1;
    unsigned int  useable:1;
};

int host_set_tls_base(void *base) {
    struct user_desc u_info;
    // Clear struct, we can't use memset here easily without libc.
    for (int i = 0; i < sizeof(struct user_desc); i++) {
        ((char*)&u_info)[i] = 0;
    }
    u_info.entry_number = (unsigned int)-1;
    u_info.base_addr = (unsigned int)base;
    u_info.limit = 0xfffff;
    u_info.seg_32bit = 1;
    u_info.contents = 0; 
    u_info.read_exec_only = 0;
    u_info.limit_in_pages = 1;
    u_info.seg_not_present = 0;
    u_info.useable = 1;

    long ret = syscall1(SYS_set_thread_area, (long)&u_info);
    if (ret == 0) {
        int segment = (u_info.entry_number * 8) | 3;
        asm volatile("mov %0, %%gs" :: "r"(segment));
    }
    return (int)ret;
}

int host_get_tls_base(void **base) {
    *base = 0; 
    return 0;
}
#endif

// We need custom strlen and strncmp since we don't have libc
static int my_strncmp(const char *s1, const char *s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i]) return (unsigned char)s1[i] - (unsigned char)s2[i];
        if (s1[i] == '\0') return 0;
    }
    return 0;
}

char *host_getenv(loader_context_t *ctx, const char *name) {
    if (!ctx || !ctx->runtime.boot.envp || !name) return NULL;
    
    // Calculate length of name
    size_t name_len = 0;
    while (name[name_len]) name_len++;

    char **envp = ctx->runtime.boot.envp;
    while (*envp) {
        if (my_strncmp(*envp, name, name_len) == 0 && (*envp)[name_len] == '=') {
            return (*envp) + name_len + 1;
        }
        envp++;
    }
    return NULL;
}

struct timespec {
    long tv_sec;
    long tv_nsec;
};

uint64_t host_get_time_ns(void) {
    struct timespec ts;
    // CLOCK_MONOTONIC is 1
    long ret = syscall2(SYS_clock_gettime, 1, (long)&ts);
    if (ret != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

int host_getpid(void) {
    return (int)syscall0(SYS_getpid);
}

