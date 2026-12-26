#include "loader_output.h"
#include "platform_api.h"

void loader_output_write(int fd, const char *buf, size_t count) {
    /* Simple wrapper for now, handles partial writes minimally */
    size_t written = 0;
    while (written < count) {
        ssize_t ret = host_file_write(fd, buf + written, count - written);
        if (ret <= 0) {
            break; // Handle error gracefully (loader should probably ignore print errors)
        }
        written += ret;
    }
}
