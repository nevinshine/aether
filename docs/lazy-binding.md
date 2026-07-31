# Lazy Binding (PLT / GOT)

To minimize startup overhead, Aether supports lazy function resolution (lazy binding). When a shared library calls an external function, the linker defers the actual symbol resolution until the exact moment the function is first executed.

## Mechanics

1. **JMPREL Table**: During relocation (Pass 3), Aether identifies `R_X86_64_JUMP_SLOT` relocations. Instead of resolving the symbol immediately, Aether merely biases the Global Offset Table (GOT) slot by adding the object's `load_bias`.
2. **GOT Setup**: The GOT initially points back to the next instruction in the Procedure Linkage Table (PLT).
3. **PLT Header**: The PLT pushes the relocation index and the object's identifier onto the stack, then jumps to `GOT[2]`.
4. **Trampoline**: Aether initializes `GOT[1]` with a pointer to the current `loaded_object` and `GOT[2]` with a pointer to a custom assembly trampoline (`src/trampoline.s`).
5. **Resolution**: The trampoline preserves all CPU registers, swaps `%fs` to the host context, and invokes the C resolver `aether_dl_runtime_resolve`.
6. **Execution**: The resolver finds the absolute symbol memory address, updates the GOT slot permanently, swaps `%fs` back to the guest, and returns. The trampoline then transparently jumps to the resolved function!
