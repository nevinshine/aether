#ifndef AETHER_PLATFORM_API_H
#define AETHER_PLATFORM_API_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef AETHER_ARCH_X86_64
typedef int64_t ssize_t;
typedef int64_t off_t;
#else
typedef int32_t ssize_t;
typedef int32_t off_t;
#endif

// Forward declaration
struct loader_context;

#ifndef _SSIZE_T_DEFINED
#define _SSIZE_T_DEFINED
#endif

#ifndef _OFF_T_DEFINED
#define _OFF_T_DEFINED
#endif

/* Host Environment Interface 
 * These functions must be provided by the underlying platform backend 
 * (e.g., platform/linux or platform/atlas).
 */

#define HOST_STDOUT 1

#ifndef O_RDONLY
#define O_RDONLY 0
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_PRIVATE 2
#define MAP_ANONYMOUS 0x20
#define MAP_FIXED 0x10
#define MAP_FAILED ((void *)-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

#define HOST_STDERR 2

#include <stdbool.h>

typedef struct {
    bool has_mmap;
    bool has_mprotect;
    bool has_tls;
    bool has_clock;
    bool has_env;
    bool has_shared_objects;
    bool has_exec_protection;
} platform_caps_t;

extern const platform_caps_t platform_caps;

void host_init(void);

int host_file_open(const char *path, int flags, int mode);
ssize_t host_file_read(int fd, void *buf, size_t count);
ssize_t host_file_write(int fd, const void *buf, size_t count);
off_t host_file_seek(int fd, off_t offset, int whence);
int host_file_close(int fd);

void *host_memory_map(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
int host_memory_protect(void *addr, size_t len, int prot);
int host_memory_unmap(void *addr, size_t len);

int host_set_tls_base(void *base);
int host_get_tls_base(void **base);

char *host_getenv(struct loader_context *ctx, const char *name);

uint64_t host_get_time_ns(void);
int host_getpid(void);

_Noreturn void host_exit(int status);

#endif
