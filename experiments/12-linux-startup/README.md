# Experiment 12: How Linux Starts a Process

## Hypothesis
The kernel's role in process startup ends significantly earlier than most people think. `main()` is not called by the kernel, but by user-space code.

## Prediction
If we use `strace` on a simple binary, we will see the kernel only mapping memory and loading an interpreter (the dynamic linker), followed by a massive amount of user-space setup before our code actually runs.

## Expected Timeline
```mermaid
flowchart TD
    A[execve syscall] --> B(Kernel ELF Validation)
    B --> C(Kernel mmap PT_LOAD)
    C --> D(Kernel loads PT_INTERP)
    D --> E(Jump to ld.so)
    E --> F(ld.so handles .dynamic & Relocations)
    F --> G(__libc_start_main)
    G --> H(main)
```

## Result
*(To be confirmed during our tests!)*
