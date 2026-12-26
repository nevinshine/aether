#include "format_api.h"
#include "aether_elf.h"
#include "platform_api.h"
#include "loader_string.h"
#include "loader_mem.h"
#include "loader.h"

#include "elf_priv.h"
int format_map_object(loader_context_t *ctx, struct loaded_object *obj, const char *path) {
    int fd = host_file_open(path, 0, 0); // O_RDONLY
    if (fd < 0) return -1;
    
    Elf64_Ehdr ehdr;
    if (host_file_read(fd, &ehdr, sizeof(Elf64_Ehdr)) != sizeof(Elf64_Ehdr)) {
        host_file_close(fd); return -1;
    }
    if (loader_memcmp(ehdr.e_ident, ELFMAG, SELFMAG) != 0) {
        host_file_close(fd); return -1;
    }
    if (ehdr.e_ident[EI_CLASS] != ELFCLASS64) {
        host_file_close(fd); return -1;
    }
    if (ehdr.e_ident[EI_DATA] != ELFDATA2LSB) {
        host_file_close(fd); return -1;
    }
    
    obj->ehdr = loader_perm_alloc(ctx, ALLOC_OBJECT, sizeof(Elf64_Ehdr));
    loader_memcpy(obj->ehdr, &ehdr, sizeof(Elf64_Ehdr));
    
    host_file_seek(fd, ehdr.e_phoff, SEEK_SET);
    obj->phnum = ehdr.e_phnum;
    obj->phentsize = ehdr.e_phentsize;
    obj->phdrs = loader_perm_alloc(ctx, ALLOC_PHDR, obj->phnum * sizeof(Elf64_Phdr));
    if (host_file_read(fd, obj->phdrs, obj->phnum * sizeof(Elf64_Phdr)) != (ssize_t)(obj->phnum * sizeof(Elf64_Phdr))) {
        host_file_close(fd); return -1;
    }
    
    int is_pie = (ehdr.e_type == ET_DYN);
    Elf64_Phdr *phdrs = (Elf64_Phdr *)obj->phdrs;
    
    if (is_pie) {
        uint64_t min_vaddr = (uint64_t)-1;
        uint64_t max_vaddr = 0;
        
        for (size_t i = 0; i < obj->phnum; i++) {
            if (phdrs[i].p_type == PT_LOAD) {
                if (phdrs[i].p_vaddr < min_vaddr) min_vaddr = phdrs[i].p_vaddr;
                uint64_t end_vaddr = phdrs[i].p_vaddr + phdrs[i].p_memsz;
                if (end_vaddr > max_vaddr) max_vaddr = end_vaddr;
            }
        }
        
        uint64_t aligned_min = PAGE_ALIGN(min_vaddr);
        uint64_t aligned_max = PAGE_ALIGN(max_vaddr + PAGE_SIZE - 1);
        uint64_t total_size = aligned_max - aligned_min;

        // MAP_PRIVATE | MAP_ANONYMOUS
        void *reserved = host_memory_map(NULL, total_size, 0, 2 | 32, -1, 0); 
        if (!reserved || reserved == (void*)-1) {
            host_file_close(fd); return -1;
        }
        obj->load_bias = (uint64_t)reserved - aligned_min;
        obj->map_base = reserved;
        obj->map_size = total_size;
    }

    for (size_t i = 0; i < obj->phnum; i++) {
        if (phdrs[i].p_type == PT_LOAD) {
            int prot = 0;
            if (phdrs[i].p_flags & PF_R) prot |= 1; // PROT_READ
            if (phdrs[i].p_flags & PF_W) prot |= 2; // PROT_WRITE
            if (phdrs[i].p_flags & PF_X) prot |= 4; // PROT_EXEC

            uint64_t vaddr = phdrs[i].p_vaddr + obj->load_bias;
            uint64_t offset = phdrs[i].p_offset;
            uint64_t filesz = phdrs[i].p_filesz;
            uint64_t memsz = phdrs[i].p_memsz;

            uint64_t aligned_vaddr = PAGE_ALIGN(vaddr);
            uint64_t aligned_offset = PAGE_ALIGN(offset);
            uint64_t page_offset = PAGE_OFFSET(vaddr);
            
            // MAP_PRIVATE | MAP_FIXED
            host_memory_map((void*)aligned_vaddr, filesz + page_offset, prot, 2 | 16, fd, aligned_offset);

            if (memsz > filesz) {
                uint64_t bss_start = vaddr + filesz;
                uint64_t bss_size = memsz - filesz;
                uint64_t aligned_bss_start = PAGE_ALIGN(bss_start + PAGE_SIZE - 1);
                
                uint64_t zero_fill_size = aligned_bss_start - bss_start;
                if (zero_fill_size > bss_size) zero_fill_size = bss_size;
                
                if (zero_fill_size > 0) {
                    if (!(prot & 2)) {
                        host_memory_protect((void*)PAGE_ALIGN(bss_start), PAGE_SIZE, prot | 2);
                    }
                    loader_memset((void*)bss_start, 0, zero_fill_size);
                    if (!(prot & 2)) {
                        host_memory_protect((void*)PAGE_ALIGN(bss_start), PAGE_SIZE, prot);
                    }
                }
                
                if (bss_size > zero_fill_size) {
                    uint64_t remaining_bss = bss_size - zero_fill_size;
                    host_memory_map((void*)aligned_bss_start, remaining_bss, prot, 2 | 16 | 32, -1, 0); // MAP_PRIVATE|FIXED|ANONYMOUS
                }
            }
        } else if (phdrs[i].p_type == PT_DYNAMIC) {
            obj->dynamic = (format_dynamic_t)(phdrs[i].p_vaddr + obj->load_bias);
        } else if (phdrs[i].p_type == PT_GNU_RELRO) {
            obj->relro_start = phdrs[i].p_vaddr + obj->load_bias;
            obj->relro_size = phdrs[i].p_memsz;
        } else if (phdrs[i].p_type == PT_GNU_EH_FRAME) {
            obj->eh_frame_start = phdrs[i].p_vaddr + obj->load_bias;
            obj->eh_frame_size = phdrs[i].p_memsz;
        } else if (phdrs[i].p_type == PT_TLS) {
            obj->has_tls = 1;
            obj->tls_template = phdrs[i].p_vaddr + obj->load_bias;
            obj->tls_filesz = phdrs[i].p_filesz;
            obj->tls_memsz = phdrs[i].p_memsz;
            obj->tls_align = phdrs[i].p_align;
        }
    }

    obj->entry = ehdr.e_entry + obj->load_bias;
    
    for (size_t i = 0; i < obj->phnum; i++) {
        if (phdrs[i].p_type == PT_PHDR) {
            obj->phdr_addr = phdrs[i].p_vaddr + obj->load_bias;
            break;
        }
    }
    
    if (!obj->phdr_addr) {
        obj->phdr_addr = ehdr.e_phoff + obj->load_bias;
    }

    host_file_close(fd);
    return 0;
}
