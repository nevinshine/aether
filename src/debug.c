#include "debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

static int debug_flags = 0;
static size_t log_seq = 0;

void debug_init(void) {
    const char *env = getenv("AETHER_DEBUG");
    if (!env) return;
    
    if (strstr(env, "all")) {
        debug_flags = ~0;
    } else {
        if (strstr(env, "load")) debug_flags |= DBG_LOAD;
        if (strstr(env, "reloc")) debug_flags |= DBG_RELOC;
        if (strstr(env, "syms")) debug_flags |= DBG_SYMS;
        if (strstr(env, "tls")) debug_flags |= DBG_TLS;
        if (strstr(env, "dlfcn")) debug_flags |= DBG_DLFCN;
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
    
    fprintf(stderr, "[%06zu] AETHER_%s: ", log_seq++, cat_str);
    
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fprintf(stderr, "\n");
}
