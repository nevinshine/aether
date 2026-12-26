#include "loader_mem.h"
#include "loader_format.h"
#include "loader_output.h"
#include "platform_api.h"

#include <stdarg.h>

_Noreturn void loader_panic(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char buf[1024];
    int ret = loader_vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    
    loader_output_write(HOST_STDERR, "[aether] PANIC: ", 16);
    if (ret > 0) loader_output_write(HOST_STDERR, buf, ret);
    loader_output_write(HOST_STDERR, "\n", 1);
    
    host_exit(1);
}
