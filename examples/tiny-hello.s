.global _start

.text
_start:
    mov $1, %rax        # syscall: sys_write
    mov $1, %rdi        # fd: stdout
    lea msg(%rip), %rsi # buf: msg
    mov $15, %rdx       # count: 15 bytes
    syscall

    mov $60, %rax       # syscall: sys_exit
    mov $0, %rdi        # status: 0
    syscall

.data
msg:
    .ascii "Hello, Static!\n"

.bss
.lcomm counter, 8192
