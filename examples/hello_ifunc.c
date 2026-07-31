void print_fast() {
    const char msg[] = "Hello from FAST\n";
    long ret;
    asm volatile ("syscall" : "=a"(ret) : "a"(1), "D"(1), "S"(msg), "d"(16));
}

void print_slow() {
    const char msg[] = "Hello from SLOW\n";
    long ret;
    asm volatile ("syscall" : "=a"(ret) : "a"(1), "D"(1), "S"(msg), "d"(16));
}

typedef void (*print_func_t)(void);

static print_func_t resolve_print(unsigned long hwcap) {
    if (hwcap & 1) return print_fast;
    return print_fast; // Just return fast for testing
}

void print_hello(void) __attribute__((ifunc("resolve_print")));

void _start() {
    print_hello();
    long ret;
    asm volatile ("syscall" : "=a"(ret) : "a"(60), "D"(0));
}
