#include <stdio.h>
#include <sys/mman.h>
#include <fcntl.h>

int main() {
    int fd = open("examples/tiny-hello-pie", O_RDONLY);
    void *p1 = mmap((void*)0x7f4484b9c000, 112, PROT_READ, MAP_PRIVATE | MAP_FIXED, fd, 0x1000);
    if (p1 == MAP_FAILED) perror("mmap 1");
    void *p2 = mmap(NULL, 112, PROT_READ, MAP_PRIVATE, fd, 0x1000);
    if (p2 == MAP_FAILED) perror("mmap 2");
    printf("p1: %p, p2: %p\n", p1, p2);
    return 0;
}
