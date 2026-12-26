#include "aether.h"
#include "debug.h"
#include "loader_string.h"
#include "loader_format.h"
#include "platform_api.h"
#include <stdarg.h>

static int debug_flags = 0;
static size_t log_seq = 0;

void debug_init(loader_context_t *ctx) {
    const char *env = host_getenv(ctx, "AETHER_DEBUG");
    if (!env) return;
    
    if (loader_strstr(env, "all")) {
        debug_flags = ~0;
    } else {
        if (loader_strstr(env, "load")) debug_flags |= DBG_LOAD;
        if (loader_strstr(env, "reloc")) debug_flags |= DBG_RELOC;
        if (loader_strstr(env, "syms")) debug_flags |= DBG_SYMS;
        if (loader_strstr(env, "tls")) debug_flags |= DBG_TLS;
        if (loader_strstr(env, "dlfcn")) debug_flags |= DBG_DLFCN;
    }
}

void aether_log(int category, const char *fmt, ...) {
    if (!(debug_flags & category)) return;
    
    const char *cat_str = "UNKNOWN";
    if (category == DBG_LOAD) cat_str = "LOAD";
    else if (category == DBG_RELOC) cat_str = "RELOC";
    else if (category == DBG_SYMS) cat_str = "SYMS";
    else if (category == DBG_TLS) cat_str = "TLS";
    else if (category == DBG_DLFCN) cat_str = "DLFCN";
    
    loader_fprintf(HOST_STDERR, "[%06zu] AETHER_%s: ", log_seq++, cat_str);
    
    va_list args;
    va_start(args, fmt);
    loader_vfprintf(HOST_STDERR, fmt, args);
    va_end(args);
    loader_fprintf(HOST_STDERR, "\n");
}
