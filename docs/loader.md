# ELF Loader

The loader is responsible for taking a compiled binary off disk and preparing it as an active runtime memory mapping.

## Process
1. **Validation**: Aether reads the ELF Header (`Elf64_Ehdr`) and validates the `e_ident` magic bytes (`\x7fELF`).
2. **Program Headers**: It seeks to the `e_phoff` and iterates through all `PT_LOAD` segments.
3. **Memory Mapping**: 
   - Aether computes the total virtual memory footprint required for the object (from the lowest segment `p_vaddr` to the highest `p_vaddr + p_memsz`).
   - It invokes `mmap()` to allocate this contiguous block.
   - It subsequently iterates through each `PT_LOAD` segment and loads file data into the designated memory slices. If `p_memsz` exceeds `p_filesz`, the remaining space (e.g., `.bss`) is zeroed.
4. **Dynamic Section Parsing**: Once mapped, Aether scans for the `PT_DYNAMIC` segment. It iterates over the `Elf64_Dyn` array to extract:
   - Symbol Table (`DT_SYMTAB`)
   - String Table (`DT_STRTAB`)
   - Relocations (`DT_RELA`, `DT_PLTREL`)
   - Initialization Array (`DT_INIT_ARRAY`)
   - Dependencies (`DT_NEEDED`)

After the primary executable is loaded, the loader subsystem recursively evaluates all dependencies, effectively building the complete global object mapping state prior to any relocations.
