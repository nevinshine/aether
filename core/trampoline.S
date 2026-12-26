#ifdef __x86_64__
    .global aether_dl_runtime_resolve_trampoline
    .type aether_dl_runtime_resolve_trampoline, @function

aether_dl_runtime_resolve_trampoline:
    # At this point, the stack looks like:
    # [rsp]      = reloc_index (pushed by PLT stub)
    # [rsp+8]    = link_map (pushed by PLT0)
    # [rsp+16]   = return address to caller

    # Preserve registers according to AMD64 SysV ABI
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11

    # Preserve condition codes
    pushfq

    # Setup arguments for aether_dl_runtime_resolve(reloc_index, obj)
    # The C function takes:
    # arg1 (rdi): reloc_index
    # arg2 (rsi): obj (link_map)
    # Wait, the stack has them pushed at:
    # rsp + 80 = EFLAGS
    # rsp + 88 = r11 ... rsp + 152 = rax
    # rsp + 160 = reloc_index
    # rsp + 168 = link_map
    
    mov 88(%rsp), %rdi    # arg1: reloc_index
    mov 80(%rsp), %rsi    # arg2: obj (link_map)

    # Call the C resolver
    # Ensure stack is 16-byte aligned before call
    mov %rsp, %rcx
    and $-16, %rsp
    sub $8, %rsp
    push %rcx

    call aether_dl_runtime_resolve

    pop %rsp

    # The returned address is in %rax. We need to jump to it.
    # We can store it in the stack where `reloc_index` is currently,
    # so we can `ret` to it later.
    mov %rax, 88(%rsp)

    # Restore condition codes
    popfq

    # Restore registers
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax

    # Pop the link_map
    add $8, %rsp

    # Now the stack has the target function address at the top.
    # A simple `ret` will pop it into RIP and jump to the target!
    ret
#else
    .global aether_dl_runtime_resolve_trampoline
    .type aether_dl_runtime_resolve_trampoline, @function
aether_dl_runtime_resolve_trampoline:
    hlt
#endif
