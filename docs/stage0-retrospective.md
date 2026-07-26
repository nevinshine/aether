# Stage 0 Retrospective: Reconstructing the ELF

## Surprises and Insights

* **The Kernel Doesn't Care About Sections**: This was the biggest surprise. Coming into this, the mental model was that sections (like `.text`, `.data`) drove execution. In reality, the kernel relies entirely on **Segments** (`PT_LOAD`). Sections are strictly for linkers, debuggers, and humans.
* **The `.bss` Illusion**: Memory space that is zero-filled (`.bss`) doesn't exist on disk. It is elegantly created by simply setting `p_memsz > p_filesz` in the program header.
* **The Handoff**: The kernel does very little for dynamically linked executables. It maps the segments, sees the `PT_INTERP` (requesting `ld.so`), and just hands execution over to the interpreter. 
* **The Dynamic Linker's Table**: `ld.so` needs symbol tables and string tables, but since the kernel ignores section headers, it can't use `sh_offset`. The `.dynamic` section solves this by storing raw memory addresses (like `DT_STRTAB` and `DT_SYMTAB`) so `ld.so` knows exactly where to look.
* **Lazy Binding Magic**: The GOT and PLT interplay is brilliant. The GOT initially points back into the PLT (which calls the resolver). After the first call, `ld.so` patches the GOT with the real address, making all future calls direct.

## Essential Components

| Component       |   Kernel  |     ld.so     | Linker | Debugger |
| --------------- | :-------: | :-----------: | :----: | :------: |
| ELF Header      |     ✓     |       ✓       |    ✓   |     ✓    |
| Program Headers |     ✓     |       ✓       |    ✓   |     ✓    |
| Section Headers |     ✗     |    Mostly ✗   |    ✓   |     ✓    |
| Symbol Tables   |     ✗     | ✓ (`.dynsym`) |    ✓   |     ✓    |
| `.dynamic`      |     ✗     |       ✓       |    ✓   |     ✗    |
| `PT_INTERP`     |     ✓     |       ✗       |    ✗   |     ✗    |
| Relocations     |     ✗     |       ✓       |    ✓   |     ✗    |
| Notes           | Sometimes |   Sometimes   |    ✓   |     ✓    |

Stage 0 has fundamentally shifted the perspective from "how do I parse bytes?" to "why did the architects design the handoff this way?". We are now ready to actually load these bytes into memory in Stage 1A!
