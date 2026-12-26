#include "config.h"

.global _start

.text

_start:
#ifdef AETHER_ARCH_X86_64
    // On x86_64, the initial stack pointer is in %rsp.
    // The kernel passes argc, argv, envp, auxv on the stack.
    // We pass the stack pointer to platform_bootstrap as the first argument (%rdi).
    mov %rsp, %rdi
    // Ensure 16-byte stack alignment for C functions
    and $-16, %rsp
    call platform_bootstrap
    
    // Fallback if platform_bootstrap returns
    mov $60, %rax       // SYS_exit
    mov $1, %rdi
    syscall
#elif defined(AETHER_ARCH_I386)
    // On i386, the initial stack pointer is in %esp.
    mov %esp, %eax
    // Ensure 16-byte stack alignment
    and $-16, %esp
    // Push the argument (sp) onto the stack for platform_bootstrap
    sub $12, %esp       // align to 16 bytes before push
    push %eax
    call platform_bootstrap
    
    // Fallback if platform_bootstrap returns
    mov $1, %eax        // SYS_exit
    mov $1, %ebx
    int $0x80
#endif
