extern void print_hello(void);

void _start(void) {
    print_hello();
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov $0, %%rdi\n"
        "syscall"
        : : : "rax", "rdi"
    );
}
