extern int get_final(void);
extern int get_libB_tls(void);

__thread int main_tls_var = 1000;

void _start(void)
{
    main_tls_var += 500;
    
    int valA = get_final();
    int valB = get_libB_tls();
    
    int val = 1;
    if (main_tls_var == 1500 && valA == 11 && valB == 101) {
        val = 0;
    }
    
    // We will use val as the exit code
    __asm__ volatile(
        "mov $60, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall"
        :
        : "r" ((long)val)
        : "rax","rdi");
}
