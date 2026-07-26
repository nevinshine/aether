#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <elf.h>
#include <string.h>

void print_elf_header(Elf64_Ehdr *ehdr) {
    printf("ELF Header:\n");
    printf("  Magic:   ");
    for (int i = 0; i < EI_NIDENT; i++) {
        printf("%02x ", ehdr->e_ident[i]);
    }
    printf("\n");
    printf("  Class:                             %s\n", ehdr->e_ident[EI_CLASS] == ELFCLASS64 ? "ELF64" : "Unknown");
    printf("  Data:                              %s\n", ehdr->e_ident[EI_DATA] == ELFDATA2LSB ? "2's complement, little endian" : "Unknown");
    printf("  Version:                           %d (current)\n", ehdr->e_ident[EI_VERSION]);
    printf("  OS/ABI:                            %d\n", ehdr->e_ident[EI_OSABI]);
    printf("  ABI Version:                       %d\n", ehdr->e_ident[EI_ABIVERSION]);
    printf("  Type:                              ");
    switch (ehdr->e_type) {
        case ET_NONE: printf("NONE (None)\n"); break;
        case ET_REL:  printf("REL (Relocatable file)\n"); break;
        case ET_EXEC: printf("EXEC (Executable file)\n"); break;
        case ET_DYN:  printf("DYN (Shared object file)\n"); break;
        case ET_CORE: printf("CORE (Core file)\n"); break;
        default:      printf("Unknown\n"); break;
    }
    printf("  Machine:                           %d\n", ehdr->e_machine);
    printf("  Version:                           0x%x\n", ehdr->e_version);
    printf("  Entry point address:               0x%lx\n", ehdr->e_entry);
    printf("  Start of program headers:          %ld (bytes into file)\n", ehdr->e_phoff);
    printf("  Start of section headers:          %ld (bytes into file)\n", ehdr->e_shoff);
    printf("  Flags:                             0x%x\n", ehdr->e_flags);
    printf("  Size of this header:               %d (bytes)\n", ehdr->e_ehsize);
    printf("  Size of program headers:           %d (bytes)\n", ehdr->e_phentsize);
    printf("  Number of program headers:         %d\n", ehdr->e_phnum);
    printf("  Size of section headers:           %d (bytes)\n", ehdr->e_shentsize);
    printf("  Number of section headers:         %d\n", ehdr->e_shnum);
    printf("  Section header string table index: %d\n", ehdr->e_shstrndx);

    printf("\n--- Kernel's Perspective (ELF Header) ---\n");
    printf("✓ Checks Magic, Class, and Data (must match host CPU)\n");
    printf("✓ Checks e_machine (must match CPU architecture)\n");
    printf("✓ Uses e_entry as the starting execution point\n");
    printf("✓ Uses e_phoff to find Program Headers for mapping\n");
    printf("✗ Completely ignores e_shoff (Section Headers)\n");
    printf("-----------------------------------------\n");
}

void print_program_headers(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_phnum == 0) {
        printf("\nThere are no program headers in this file.\n");
        return;
    }

    printf("\nProgram Headers:\n");
    printf("  Type           Offset             VirtAddr           PhysAddr\n");
    printf("                 FileSiz            MemSiz              Flags  Align\n");

    Elf64_Phdr *phdr = (Elf64_Phdr *)((char *)map + ehdr->e_phoff);

    for (int i = 0; i < ehdr->e_phnum; i++) {
        char type_str[32];
        switch (phdr[i].p_type) {
            case PT_NULL:    strcpy(type_str, "NULL"); break;
            case PT_LOAD:    strcpy(type_str, "LOAD"); break;
            case PT_DYNAMIC: strcpy(type_str, "DYNAMIC"); break;
            case PT_INTERP:  strcpy(type_str, "INTERP"); break;
            case PT_NOTE:    strcpy(type_str, "NOTE"); break;
            case PT_SHLIB:   strcpy(type_str, "SHLIB"); break;
            case PT_PHDR:    strcpy(type_str, "PHDR"); break;
            case PT_TLS:     strcpy(type_str, "TLS"); break;
            case PT_GNU_EH_FRAME: strcpy(type_str, "GNU_EH_FRAME"); break;
            case PT_GNU_STACK: strcpy(type_str, "GNU_STACK"); break;
            case PT_GNU_RELRO: strcpy(type_str, "GNU_RELRO"); break;
            case PT_GNU_PROPERTY: strcpy(type_str, "GNU_PROPERTY"); break;
            default:         sprintf(type_str, "0x%x", phdr[i].p_type); break;
        }

        char flags[4] = "   ";
        if (phdr[i].p_flags & PF_R) flags[0] = 'R';
        if (phdr[i].p_flags & PF_W) flags[1] = 'W';
        if (phdr[i].p_flags & PF_X) flags[2] = 'E';

        printf("  %-14s 0x%016lx 0x%016lx 0x%016lx\n", 
               type_str, phdr[i].p_offset, phdr[i].p_vaddr, phdr[i].p_paddr);
        printf("                 0x%016lx 0x%016lx  %s    0x%lx\n", 
               phdr[i].p_filesz, phdr[i].p_memsz, flags, phdr[i].p_align);
    }

    printf("\n--- Kernel's Perspective (Program Headers) ---\n");
    printf("✓ Only cares about PT_LOAD, PT_INTERP, and a few others (PT_TLS, PT_GNU_STACK)\n");
    printf("✓ Calls mmap() for every PT_LOAD segment to load it into memory\n");
    printf("✓ If MemSiz > FileSiz, it creates zero-filled memory (.bss)\n");
    printf("----------------------------------------------\n");
}

void print_section_headers(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_shnum == 0) {
        printf("\nThere are no section headers in this file.\n");
        return;
    }

    printf("\nSection Headers:\n");
    printf("  [Nr] Name              Type             Address           Offset\n");
    printf("       Size              EntSize          Flags  Link  Info  Align\n");

    Elf64_Shdr *shdr = (Elf64_Shdr *)((char *)map + ehdr->e_shoff);
    Elf64_Shdr *shstrtab = &shdr[ehdr->e_shstrndx];
    char *strtab = (char *)map + shstrtab->sh_offset;

    for (int i = 0; i < ehdr->e_shnum; i++) {
        char *name = strtab + shdr[i].sh_name;
        
        char type_str[32];
        switch (shdr[i].sh_type) {
            case SHT_NULL:          strcpy(type_str, "NULL"); break;
            case SHT_PROGBITS:      strcpy(type_str, "PROGBITS"); break;
            case SHT_SYMTAB:        strcpy(type_str, "SYMTAB"); break;
            case SHT_STRTAB:        strcpy(type_str, "STRTAB"); break;
            case SHT_RELA:          strcpy(type_str, "RELA"); break;
            case SHT_HASH:          strcpy(type_str, "HASH"); break;
            case SHT_DYNAMIC:       strcpy(type_str, "DYNAMIC"); break;
            case SHT_NOTE:          strcpy(type_str, "NOTE"); break;
            case SHT_NOBITS:        strcpy(type_str, "NOBITS"); break;
            case SHT_REL:           strcpy(type_str, "REL"); break;
            case SHT_SHLIB:         strcpy(type_str, "SHLIB"); break;
            case SHT_DYNSYM:        strcpy(type_str, "DYNSYM"); break;
            case SHT_INIT_ARRAY:    strcpy(type_str, "INIT_ARRAY"); break;
            case SHT_FINI_ARRAY:    strcpy(type_str, "FINI_ARRAY"); break;
            case SHT_PREINIT_ARRAY: strcpy(type_str, "PREINIT_ARRAY"); break;
            case SHT_GROUP:         strcpy(type_str, "GROUP"); break;
            case SHT_SYMTAB_SHNDX:  strcpy(type_str, "SYMTAB_SHNDX"); break;
            case 0x6fffffff:        strcpy(type_str, "VERSYM"); break;
            case 0x6ffffffe:        strcpy(type_str, "VERNEED"); break;
            case 0x6ffffff6:        strcpy(type_str, "GNU_HASH"); break;
            default:                sprintf(type_str, "0x%08x", shdr[i].sh_type); break;
        }

        char flags[16] = "";
        if (shdr[i].sh_flags & SHF_WRITE) strcat(flags, "W");
        if (shdr[i].sh_flags & SHF_ALLOC) strcat(flags, "A");
        if (shdr[i].sh_flags & SHF_EXECINSTR) strcat(flags, "X");
        if (shdr[i].sh_flags & SHF_MERGE) strcat(flags, "M");
        if (shdr[i].sh_flags & SHF_STRINGS) strcat(flags, "S");
        if (shdr[i].sh_flags & SHF_INFO_LINK) strcat(flags, "I");
        if (shdr[i].sh_flags & SHF_LINK_ORDER) strcat(flags, "L");
        if (shdr[i].sh_flags & SHF_OS_NONCONFORMING) strcat(flags, "O");
        if (shdr[i].sh_flags & SHF_GROUP) strcat(flags, "G");
        if (shdr[i].sh_flags & SHF_TLS) strcat(flags, "T");

        printf("  [%2d] %-17s %-16s %016lx  %08lx\n",
               i, name, type_str, shdr[i].sh_addr, shdr[i].sh_offset);
        printf("       %016lx  %016lx %3s      %2d    %2d     %ld\n",
               shdr[i].sh_size, shdr[i].sh_entsize, flags, shdr[i].sh_link, shdr[i].sh_info, shdr[i].sh_addralign);
    }

    printf("\n--- Kernel's Perspective (Section Headers) ---\n");
    printf("✗ The kernel doesn't look at these at all during execution!\n");
    printf("✓ They are strictly for linkers (ld), debuggers (gdb), and analysis tools\n");
    printf("----------------------------------------------\n");
}

void print_symbol_table(Elf64_Ehdr *ehdr, void *map, Elf64_Shdr *sym_shdr, const char *name) {
    if (sym_shdr->sh_entsize == 0) return;

    int num_syms = sym_shdr->sh_size / sym_shdr->sh_entsize;
    Elf64_Sym *syms = (Elf64_Sym *)((char *)map + sym_shdr->sh_offset);
    
    Elf64_Shdr *shdr = (Elf64_Shdr *)((char *)map + ehdr->e_shoff);
    Elf64_Shdr *str_shdr = &shdr[sym_shdr->sh_link];
    char *strtab = (char *)map + str_shdr->sh_offset;

    printf("\nSymbol table '%s' contains %d entries:\n", name, num_syms);
    printf("   Num:    Value          Size Type    Bind   Vis      Ndx Name\n");

    for (int i = 0; i < num_syms; i++) {
        char *sym_name = strtab + syms[i].st_name;
        
        char type_str[16];
        switch (ELF64_ST_TYPE(syms[i].st_info)) {
            case STT_NOTYPE:  strcpy(type_str, "NOTYPE"); break;
            case STT_OBJECT:  strcpy(type_str, "OBJECT"); break;
            case STT_FUNC:    strcpy(type_str, "FUNC"); break;
            case STT_SECTION: strcpy(type_str, "SECTION"); break;
            case STT_FILE:    strcpy(type_str, "FILE"); break;
            case STT_COMMON:  strcpy(type_str, "COMMON"); break;
            case STT_TLS:     strcpy(type_str, "TLS"); break;
            default:          sprintf(type_str, "%d", ELF64_ST_TYPE(syms[i].st_info)); break;
        }

        char bind_str[16];
        switch (ELF64_ST_BIND(syms[i].st_info)) {
            case STB_LOCAL:  strcpy(bind_str, "LOCAL"); break;
            case STB_GLOBAL: strcpy(bind_str, "GLOBAL"); break;
            case STB_WEAK:   strcpy(bind_str, "WEAK"); break;
            default:         sprintf(bind_str, "%d", ELF64_ST_BIND(syms[i].st_info)); break;
        }
        
        char vis_str[16];
        switch (ELF64_ST_VISIBILITY(syms[i].st_other)) {
            case STV_DEFAULT:   strcpy(vis_str, "DEFAULT"); break;
            case STV_INTERNAL:  strcpy(vis_str, "INTERNAL"); break;
            case STV_HIDDEN:    strcpy(vis_str, "HIDDEN"); break;
            case STV_PROTECTED: strcpy(vis_str, "PROTECTED"); break;
            default:            sprintf(vis_str, "%d", ELF64_ST_VISIBILITY(syms[i].st_other)); break;
        }
        
        char ndx_str[16];
        if (syms[i].st_shndx == SHN_UNDEF) strcpy(ndx_str, "UND");
        else if (syms[i].st_shndx == SHN_ABS) strcpy(ndx_str, "ABS");
        else if (syms[i].st_shndx == SHN_COMMON) strcpy(ndx_str, "COM");
        else sprintf(ndx_str, "%d", syms[i].st_shndx);

        printf(" %5d: %016lx %5ld %-7s %-6s %-7s %4s %s\n",
               i, syms[i].st_value, syms[i].st_size, type_str, bind_str, vis_str, ndx_str, sym_name);
    }
}

void print_symbols(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_shnum == 0) return;

    Elf64_Shdr *shdr = (Elf64_Shdr *)((char *)map + ehdr->e_shoff);
    Elf64_Shdr *shstrtab = &shdr[ehdr->e_shstrndx];
    char *strtab = (char *)map + shstrtab->sh_offset;

    for (int i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type == SHT_SYMTAB || shdr[i].sh_type == SHT_DYNSYM) {
            char *name = strtab + shdr[i].sh_name;
            print_symbol_table(ehdr, map, &shdr[i], name);
        }
    }
    
    printf("\n--- Kernel's Perspective (Symbols) ---\n");
    printf("✗ The kernel doesn't care about symbol tables! It only cares about memory segments.\n");
    printf("✓ The dynamic linker (ld.so) running in user-space uses .dynsym for lazy binding.\n");
    printf("--------------------------------------\n");
}

void print_interp(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_phnum == 0) return;

    Elf64_Phdr *phdr = (Elf64_Phdr *)((char *)map + ehdr->e_phoff);
    for (int i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_INTERP) {
            char *interp = (char *)map + phdr[i].p_offset;
            printf("\nInterpreter (PT_INTERP):\n");
            printf("  [Requesting program interpreter: %s]\n", interp);
            
            printf("\n--- Kernel's Perspective (PT_INTERP) ---\n");
            printf("✓ The kernel reads this string (e.g. /lib64/ld-linux-x86-64.so.2)\n");
            printf("✓ The kernel maps THIS file (the interpreter) into memory instead of executing the binary directly\n");
            printf("✓ The kernel transfers execution to the INTERPRETER's entry point!\n");
            printf("----------------------------------------\n");
            return;
        }
    }
}

void print_dynamic(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_shnum == 0) return;

    Elf64_Shdr *shdr = (Elf64_Shdr *)((char *)map + ehdr->e_shoff);
    Elf64_Shdr *dyn_shdr = NULL;
    
    for (int i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type == SHT_DYNAMIC) {
            dyn_shdr = &shdr[i];
            break;
        }
    }
    
    if (!dyn_shdr) return;
    
    Elf64_Dyn *dyn = (Elf64_Dyn *)((char *)map + dyn_shdr->sh_offset);
    int num_dyn = dyn_shdr->sh_size / dyn_shdr->sh_entsize;
    
    char *dynstr = NULL;
    for (int i = 0; i < num_dyn; i++) {
        if (dyn[i].d_tag == DT_STRTAB) {
            for (int j = 0; j < ehdr->e_shnum; j++) {
                if (shdr[j].sh_addr <= dyn[i].d_un.d_ptr && dyn[i].d_un.d_ptr < shdr[j].sh_addr + shdr[j].sh_size) {
                    dynstr = (char *)map + shdr[j].sh_offset + (dyn[i].d_un.d_ptr - shdr[j].sh_addr);
                    break;
                }
            }
            break;
        }
    }

    printf("\nDynamic section contains %d entries:\n", num_dyn);
    printf("  Tag                Type                 Name/Value\n");
    
    for (int i = 0; i < num_dyn; i++) {
        char type_str[32];
        char val_str[128];
        sprintf(val_str, "0x%lx", dyn[i].d_un.d_val);
        
        switch (dyn[i].d_tag) {
            case DT_NULL:     strcpy(type_str, "NULL"); break;
            case DT_NEEDED:   
                strcpy(type_str, "NEEDED"); 
                if (dynstr) sprintf(val_str, "Shared library: [%s]", dynstr + dyn[i].d_un.d_val);
                break;
            case DT_PLTGOT:   strcpy(type_str, "PLTGOT"); break;
            case DT_HASH:     strcpy(type_str, "HASH"); break;
            case DT_STRTAB:   strcpy(type_str, "STRTAB"); break;
            case DT_SYMTAB:   strcpy(type_str, "SYMTAB"); break;
            case DT_RELA:     strcpy(type_str, "RELA"); break;
            case DT_RELASZ:   strcpy(type_str, "RELASZ"); break;
            case DT_RELAENT:  strcpy(type_str, "RELAENT"); break;
            case DT_STRSZ:    strcpy(type_str, "STRSZ"); break;
            case DT_SYMENT:   strcpy(type_str, "SYMENT"); break;
            case DT_INIT:     strcpy(type_str, "INIT"); break;
            case DT_FINI:     strcpy(type_str, "FINI"); break;
            case DT_SONAME:   
                strcpy(type_str, "SONAME"); 
                if (dynstr) sprintf(val_str, "Library soname: [%s]", dynstr + dyn[i].d_un.d_val);
                break;
            case DT_RPATH:    strcpy(type_str, "RPATH"); break;
            case DT_SYMBOLIC: strcpy(type_str, "SYMBOLIC"); break;
            case DT_REL:      strcpy(type_str, "REL"); break;
            case DT_RELSZ:    strcpy(type_str, "RELSZ"); break;
            case DT_RELENT:   strcpy(type_str, "RELENT"); break;
            case DT_PLTREL:   strcpy(type_str, "PLTREL"); break;
            case DT_DEBUG:    strcpy(type_str, "DEBUG"); break;
            case DT_TEXTREL:  strcpy(type_str, "TEXTREL"); break;
            case DT_JMPREL:   strcpy(type_str, "JMPREL"); break;
            case DT_BIND_NOW: strcpy(type_str, "BIND_NOW"); break;
            case DT_INIT_ARRAY: strcpy(type_str, "INIT_ARRAY"); break;
            case DT_FINI_ARRAY: strcpy(type_str, "FINI_ARRAY"); break;
            case DT_INIT_ARRAYSZ: strcpy(type_str, "INIT_ARRAYSZ"); break;
            case DT_FINI_ARRAYSZ: strcpy(type_str, "FINI_ARRAYSZ"); break;
            case DT_RUNPATH:  
                strcpy(type_str, "RUNPATH"); 
                if (dynstr) sprintf(val_str, "Library runpath: [%s]", dynstr + dyn[i].d_un.d_val);
                break;
            case DT_FLAGS:    strcpy(type_str, "FLAGS"); break;
            case DT_PREINIT_ARRAY: strcpy(type_str, "PREINIT_ARRAY"); break;
            case DT_PREINIT_ARRAYSZ: strcpy(type_str, "PREINIT_ARRAYSZ"); break;
            case DT_SYMTAB_SHNDX: strcpy(type_str, "SYMTAB_SHNDX"); break;
            case 0x6ffffff0:  strcpy(type_str, "VERSYM"); break;
            case 0x6ffffffe:  strcpy(type_str, "VERNEED"); break;
            case 0x6fffffff:  strcpy(type_str, "VERNEEDNUM"); break;
            case 0x6ffffff9:  strcpy(type_str, "RELACOUNT"); break;
            case 0x6ffffffb:  strcpy(type_str, "FLAGS_1"); break;
            case 0x6ffffffc:  strcpy(type_str, "VERDEF"); break;
            case 0x6ffffffd:  strcpy(type_str, "VERDEFNUM"); break;
            case 0x6ffffff5:  strcpy(type_str, "GNU_HASH"); break;
            default:          sprintf(type_str, "0x%016lx", dyn[i].d_tag); break;
        }
        
        printf(" 0x%016lx (%-15s) %s\n", dyn[i].d_tag, type_str, val_str);
        if (dyn[i].d_tag == DT_NULL) break;
    }
    
    printf("\n--- Kernel's Perspective (.dynamic) ---\n");
    printf("✗ The kernel doesn't process the .dynamic section.\n");
    printf("✓ The dynamic linker (ld.so) reads this section to find shared libraries (DT_NEEDED),\n");
    printf("  symbol tables (DT_SYMTAB), and relocations (DT_JMPREL) to wire up the process.\n");
    printf("---------------------------------------\n");
}

void print_relocations(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_shnum == 0) return;

    Elf64_Shdr *shdr = (Elf64_Shdr *)((char *)map + ehdr->e_shoff);
    Elf64_Shdr *shstrtab = &shdr[ehdr->e_shstrndx];
    char *strtab_sec = (char *)map + shstrtab->sh_offset;

    int printed_perspectives = 0;

    for (int i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type == SHT_RELA) {
            char *name = strtab_sec + shdr[i].sh_name;
            int num_relocs = shdr[i].sh_size / shdr[i].sh_entsize;
            Elf64_Rela *relas = (Elf64_Rela *)((char *)map + shdr[i].sh_offset);
            
            Elf64_Shdr *sym_shdr = &shdr[shdr[i].sh_link];
            Elf64_Sym *syms = (Elf64_Sym *)((char *)map + sym_shdr->sh_offset);
            Elf64_Shdr *str_shdr = &shdr[sym_shdr->sh_link];
            char *strtab = (char *)map + str_shdr->sh_offset;

            printf("\nRelocation section '%s' contains %d entries:\n", name, num_relocs);
            printf("  Offset          Info           Type           Sym. Value    Sym. Name + Addend\n");

            for (int j = 0; j < num_relocs; j++) {
                uint32_t sym_idx = ELF64_R_SYM(relas[j].r_info);
                uint32_t type = ELF64_R_TYPE(relas[j].r_info);
                
                char *sym_name = "";
                uint64_t sym_val = 0;
                if (sym_idx != 0) {
                    sym_name = strtab + syms[sym_idx].st_name;
                    sym_val = syms[sym_idx].st_value;
                }
                
                char type_str[32];
                switch (type) {
                    case R_X86_64_NONE:      strcpy(type_str, "R_X86_64_NONE"); break;
                    case R_X86_64_64:        strcpy(type_str, "R_X86_64_64"); break;
                    case R_X86_64_PC32:      strcpy(type_str, "R_X86_64_PC32"); break;
                    case R_X86_64_GOT32:     strcpy(type_str, "R_X86_64_GOT32"); break;
                    case R_X86_64_PLT32:     strcpy(type_str, "R_X86_64_PLT32"); break;
                    case R_X86_64_COPY:      strcpy(type_str, "R_X86_64_COPY"); break;
                    case R_X86_64_GLOB_DAT:  strcpy(type_str, "R_X86_64_GLOB_DAT"); break;
                    case R_X86_64_JUMP_SLOT: strcpy(type_str, "R_X86_64_JUMP_SLOT"); break;
                    case R_X86_64_RELATIVE:  strcpy(type_str, "R_X86_64_RELATIVE"); break;
                    case R_X86_64_GOTPCREL:  strcpy(type_str, "R_X86_64_GOTPCREL"); break;
                    default:                 sprintf(type_str, "%d", type); break;
                }

                if (sym_idx != 0) {
                    if (relas[j].r_addend != 0) {
                        printf("%012lx  %012lx %-17s %016lx %s + %lx\n", 
                               relas[j].r_offset, relas[j].r_info, type_str, sym_val, sym_name, relas[j].r_addend);
                    } else {
                        printf("%012lx  %012lx %-17s %016lx %s\n", 
                               relas[j].r_offset, relas[j].r_info, type_str, sym_val, sym_name);
                    }
                } else {
                    printf("%012lx  %012lx %-17s %16s %lx\n", 
                           relas[j].r_offset, relas[j].r_info, type_str, "", relas[j].r_addend);
                }
            }
            if (!printed_perspectives) {
                printf("\n--- Three Perspectives (Relocations) ---\n");
                printf("Kernel's Perspective\n--------------------\n");
                printf("✓ Maps PT_LOAD segments\n✓ Reads PT_INTERP\n✓ Transfers control\n✗ Never resolves symbols or relocations\n\n");
                printf("Dynamic Linker's Perspective\n----------------------------\n");
                printf("✓ Reads .dynamic\n✓ Loads shared libraries\n✓ Resolves relocations (SHT_RELA)\n✓ Patches GOT/PLT\n\n");
                printf("Program's Perspective\n---------------------\n");
                printf("printf() simply works. malloc() simply works. The program never knows the machinery underneath.\n");
                printf("----------------------------------------\n");
                printed_perspectives = 1;
            }
        }
    }
}

void print_notes(Elf64_Ehdr *ehdr, void *map) {
    if (ehdr->e_phnum == 0) return;

    Elf64_Phdr *phdr = (Elf64_Phdr *)((char *)map + ehdr->e_phoff);
    int printed_perspectives = 0;

    for (int i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_NOTE) {
            printf("\nNote section at offset 0x%08lx (size: %ld bytes):\n", phdr[i].p_offset, phdr[i].p_filesz);
            
            char *note_data = (char *)map + phdr[i].p_offset;
            char *end = note_data + phdr[i].p_filesz;
            
            while (note_data < end) {
                Elf64_Nhdr *nhdr = (Elf64_Nhdr *)note_data;
                if (nhdr->n_namesz == 0) break; // sanity check
                
                char *name = note_data + sizeof(Elf64_Nhdr);
                char *desc = name + ((nhdr->n_namesz + 3) & ~3);
                
                printf("  Owner: %-8s  Data size: 0x%08x  Type: 0x%08x\n", name, nhdr->n_descsz, nhdr->n_type);
                
                note_data = desc + ((nhdr->n_descsz + 3) & ~3);
            }

            if (!printed_perspectives) {
                printf("\n--- Three Perspectives (Notes) ---\n");
                printf("Kernel's Perspective\n--------------------\n");
                printf("✓ May inspect specific notes (platform-dependent)\n");
                printf("✓ Usually ignores most notes for execution\n\n");
                printf("Dynamic Linker's Perspective\n----------------------------\n");
                printf("✓ May use GNU property notes\n");
                printf("✓ Otherwise largely ignores them\n\n");
                printf("Developer's Perspective\n-----------------------\n");
                printf("✓ Build IDs\n");
                printf("✓ ABI metadata\n");
                printf("✓ Toolchain metadata\n");
                printf("----------------------------------\n");
                printed_perspectives = 1;
            }
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <elf-file>\n", argv[0]);
        exit(1);
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        exit(1);
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        exit(1);
    }

    void *map = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED) {
        perror("mmap");
        exit(1);
    }

    Elf64_Ehdr *ehdr = (Elf64_Ehdr *)map;
    
    // Check magic bytes
    if (ehdr->e_ident[EI_MAG0] != ELFMAG0 ||
        ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
        ehdr->e_ident[EI_MAG2] != ELFMAG2 ||
        ehdr->e_ident[EI_MAG3] != ELFMAG3) {
        fprintf(stderr, "Error: Not an ELF file\n");
        exit(1);
    }

    print_elf_header(ehdr);
    print_interp(ehdr, map);
    print_program_headers(ehdr, map);
    print_dynamic(ehdr, map);
    print_section_headers(ehdr, map);
    print_symbols(ehdr, map);
    print_relocations(ehdr, map);
    print_notes(ehdr, map);

    munmap(map, st.st_size);
    close(fd);
    return 0;
}
