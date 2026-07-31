# Relocations

Relocations are the mechanism by which the runtime linker connects distinct shared objects and executables together. Because Position Independent Executables (PIE) and shared libraries are mapped at random addresses during runtime, the linker must "fix up" hardcoded memory references within the object code.

Aether processes relocations in three distinct multi-object passes to ensure dependencies are resolved in the correct architectural order.

## Pass 1: Local (`R_X86_64_RELATIVE`)
These are internal pointer fix-ups. They do not depend on symbol resolution. The linker simply adds the object's dynamic `load_bias` to the embedded address.

## Pass 2: Data Transfer (`R_X86_64_COPY`)
The executable often defines storage for global variables exported by shared libraries inside its `.bss` section. The `COPY` relocation instructs Aether to find the original variable in the shared library, and `memcpy` it into the executable's memory space. This pass must happen before standard symbol bindings, ensuring subsequent pointers correctly refer to the executable's copied instance rather than the library's local instance.

## Pass 3: Global Binding
Resolving symbols across the entire dependency graph.
- **`R_X86_64_GLOB_DAT` / `R_X86_64_64`**: Resolves data pointers. The target address is replaced with the absolute memory address of the resolved symbol.
- **`R_X86_64_JUMP_SLOT`**: Used for functions. Aether supports lazy resolution, so during this pass, it biases the GOT to trigger a trampoline on the first function call rather than resolving the symbol immediately.
- **`R_X86_64_TPOFF64` / `TPOFF32`**: Initial-Exec TLS relocations. Resolves to the static offset of a thread-local variable relative to `%fs`.
- **`R_X86_64_DTPMOD64`**: General Dynamic TLS module ID.
- **`R_X86_64_DTPOFF64`**: General Dynamic TLS variable offset within its module.
