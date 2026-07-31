void _start(void) {
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov $0, %%rdi\n"
        "syscall"
        : : : "rax", "rdi"
    );
}
