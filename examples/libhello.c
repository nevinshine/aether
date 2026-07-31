void print_hello(void) {
    const char msg[] = "Hello, Aether!\n";
    __asm__ volatile(
        "mov $1, %%rax\n"
        "mov $1, %%rdi\n"
        "mov %0, %%rsi\n"
        "mov $15, %%rdx\n"
        "syscall\n"
        : : "r"(msg) : "rax", "rdi", "rsi", "rdx"
    );
}
