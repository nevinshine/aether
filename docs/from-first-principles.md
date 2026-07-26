# Systems from First Principles

This document serves as our textbook, written as we reconstruct the major components of modern operating systems and execution environments. For every concept we implement, we answer the fundamental "Why?".

## ELF Format (Executable and Linkable Format)

### Q: Why is ELF split into sections and segments?
**Answer:** 
- **Sections** exist for linkers. They hold logical groupings of data like symbols, string tables, and relocations.
- **Segments** exist for loaders. They hold memory regions that need to be mapped (like `PT_LOAD`).
The kernel never needs debug symbols, so it completely ignores sections during process execution. The linker needs symbols and relocations, so it uses sections.

**How will this matter later?**
When we build the loader (Stage 1A), we will completely ignore `e_shoff` (section headers) and only loop through `e_phoff` (program headers).

### Q: Why does Linux need `e_machine` before it even looks at program headers?
**Answer:**
If the architecture in `e_machine` (e.g., x86_64 vs ARM) doesn't match the host CPU, the binary simply cannot run. The kernel checks this first to fail fast before doing the expensive work of parsing program headers or setting up memory.

**How will this matter later?**
In our loader's `main()`, we will explicitly check `e_machine` against `EM_X86_64` and exit early if it doesn't match, exactly mimicking the kernel's fail-fast behavior.

### Q: Why are segments page-aligned?
**Answer:**
The loader uses `mmap()` to map the file into virtual memory. The memory management unit (MMU) in the CPU operates on pages (usually 4KB). Thus, memory permissions (Read/Write/Execute) and mappings can only be set on a per-page boundary. If segments weren't page-aligned, they couldn't be cleanly mapped by the OS.

**How will this matter later?**
When making `mmap` calls, we must bitwise AND the virtual address with `~(PAGE_SIZE - 1)` to align it, or the kernel will return `EINVAL`.

### Q: Why isn't `.bss` stored in the ELF file on disk, but takes up memory when loaded?
**Answer:**
Because zero-filled memory contains no information. If a program allocates an uninitialized gigabyte array, saving a billion zeroes to disk would be a massive waste of storage. Instead, the compiler records `p_memsz > p_filesz`. The loader creates the memory that never existed on disk and zeroes it.

**How will this matter later?**
In Stage 1A, our loader logic will look like this:
```c
if (phdr->p_memsz > phdr->p_filesz) {
    memset(mapped_address + phdr->p_filesz, 0, phdr->p_memsz - phdr->p_filesz);
}
```
This is where `.bss` is physically created.

## Observations from the Field

### Observation 1: The ELF header never mentions .text
**Question:** How can the kernel execute code without knowing where `.text` is?
**Answer:** Because execution is based entirely on `PT_LOAD` segments, not section names. The kernel blindly maps segments based on offset and length, and relies on `e_entry` to tell it exactly where to jump. The linker already packed `.text` into one of those segments.
