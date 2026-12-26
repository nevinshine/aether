#include "loader_format.h"
#include "loader_output.h"
#include "loader_string.h"
#include "platform_api.h"

int loader_snprintf(char *str, size_t size, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = loader_vsnprintf(str, size, format, ap);
    va_end(ap);
    return ret;
}

int loader_fprintf(int fd, const char *format, ...) {
    char buf[1024]; /* Fixed stack buffer for formatting */
    va_list ap;
    va_start(ap, format);
    int ret = loader_vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    
    if (ret > 0) {
        loader_output_write(fd, buf, ret);
    }
    return ret;
}

int loader_printf(const char *format, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, format);
    int ret = loader_vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    
    if (ret > 0) {
        loader_output_write(HOST_STDOUT, buf, ret);
    }
    return ret;
}

int loader_vfprintf(int fd, const char *format, va_list ap) {
    char buf[1024];
    int ret = loader_vsnprintf(buf, sizeof(buf), format, ap);
    if (ret > 0) {
        loader_output_write(fd, buf, ret);
    }
    return ret;
}
