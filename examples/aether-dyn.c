extern int get_final(void);

void _start(void)
{
    int val = get_final();
    
    // We will use val as the exit code
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall"
        :
        : "r" ((long)val)
        : "rax","rdi");
}
