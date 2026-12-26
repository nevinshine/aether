    .global _start
    .type _start, @function

_start:
    # Atlas is i386 (32-bit).
    # ESP points to: argc, argv[0], ..., NULL, envp[0], ..., NULL, auxv...
    
    movl %esp, %eax    # Pass the stack pointer to atlas_entry
    pushl %eax
    call atlas_entry
    
    # We should not reach here, atlas_entry calls host_exit.
    # But just in case, trigger a trap.
    hlt
