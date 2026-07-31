#include "debug.h"
#include "aether.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

struct loader_context ctx;

void add_object(struct loaded_object *obj) {
    if (ctx.object_count < MAX_OBJECTS) {
        ctx.objects[ctx.object_count++] = obj;
    }
}

void remove_object(struct loaded_object *obj) {
    for (size_t i = 0; i < ctx.object_count; i++) {
        if (ctx.objects[i] == obj) {
            // Swap with the last element and pop
            ctx.objects[i] = ctx.objects[ctx.object_count - 1];
            ctx.object_count--;
            break;
        }
    }
}

struct loaded_object *find_object_by_name(const char *name) {
    for (size_t i = 0; i < ctx.object_count; i++) {
        if (ctx.objects[i]->state == OBJ_UNMAPPED || ctx.objects[i]->state == OBJ_UNLOADING) continue;
        if (ctx.objects[i]->soname && strcmp(ctx.objects[i]->soname, name) == 0) return ctx.objects[i];
        if (ctx.objects[i]->name && strcmp(ctx.objects[i]->name, name) == 0) return ctx.objects[i];
    }
    return NULL;
}

struct loaded_object* load_elf(const char *path) {
    struct loaded_object *existing = find_object_by_name(path);
    if (existing) return existing;

    struct loaded_object *result = malloc(sizeof(struct loaded_object));
    memset(result, 0, sizeof(*result));
    result->refcount = 1;
    result->name = strdup(path);
    
    add_object(result);

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return NULL;
    }

    if (read(fd, &result->ehdr, sizeof(Elf64_Ehdr)) != sizeof(Elf64_Ehdr)) {
        close(fd); return NULL;
    }

    if (memcmp(result->ehdr.e_ident, ELFMAG, SELFMAG) != 0) {
        close(fd); return NULL;
    }

    lseek(fd, result->ehdr.e_phoff, SEEK_SET);
    result->phnum = result->ehdr.e_phnum;
    result->phdrs = malloc(result->phnum * sizeof(Elf64_Phdr));
    if (read(fd, result->phdrs, result->phnum * sizeof(Elf64_Phdr)) != (ssize_t)(result->phnum * sizeof(Elf64_Phdr))) {
        close(fd); return NULL;
    }

    int is_pie = (result->ehdr.e_type == ET_DYN);

    if (is_pie) {
        uint64_t min_vaddr = (uint64_t)-1;
        uint64_t max_vaddr = 0;
        
        for (size_t i = 0; i < result->phnum; i++) {
            if (result->phdrs[i].p_type == PT_LOAD) {
                if (result->phdrs[i].p_vaddr < min_vaddr) min_vaddr = result->phdrs[i].p_vaddr;
                uint64_t end_vaddr = result->phdrs[i].p_vaddr + result->phdrs[i].p_memsz;
                if (end_vaddr > max_vaddr) max_vaddr = end_vaddr;
            }
        }
        
        uint64_t aligned_min = PAGE_ALIGN(min_vaddr);
        uint64_t aligned_max = PAGE_ALIGN(max_vaddr + PAGE_SIZE - 1);
        uint64_t total_size = aligned_max - aligned_min;

        void *reserved = mmap(NULL, total_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (reserved == MAP_FAILED) {
            close(fd); return NULL;
        }
        result->load_bias = (uint64_t)reserved - aligned_min;
        result->map_base = reserved;
        result->map_size = total_size;
    }

    for (size_t i = 0; i < result->phnum; i++) {
        if (result->phdrs[i].p_type == PT_LOAD) {
            int prot = 0;
            if (result->phdrs[i].p_flags & PF_R) prot |= PROT_READ;
            if (result->phdrs[i].p_flags & PF_W) prot |= PROT_WRITE;
            if (result->phdrs[i].p_flags & PF_X) prot |= PROT_EXEC;

            uint64_t vaddr = result->phdrs[i].p_vaddr + result->load_bias;
            uint64_t offset = result->phdrs[i].p_offset;
            uint64_t filesz = result->phdrs[i].p_filesz;
            uint64_t memsz = result->phdrs[i].p_memsz;

            uint64_t aligned_vaddr = PAGE_ALIGN(vaddr);
            uint64_t aligned_offset = PAGE_ALIGN(offset);
            uint64_t page_offset = PAGE_OFFSET(vaddr);
            
            mmap((void*)aligned_vaddr, filesz + page_offset, prot, MAP_PRIVATE | MAP_FIXED, fd, aligned_offset);

            if (memsz > filesz) {
                uint64_t bss_start = vaddr + filesz;
                uint64_t bss_size = memsz - filesz;
                uint64_t file_mapped_end = (bss_start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
                
                if (file_mapped_end > bss_start) {
                    uint64_t zero_len = file_mapped_end - bss_start;
                    if (zero_len > bss_size) zero_len = bss_size;
                    if (prot & PROT_WRITE) memset((void*)bss_start, 0, zero_len);
                }

                uint64_t anon_start = file_mapped_end;
                if (bss_start + bss_size > anon_start) {
                    uint64_t anon_size = bss_start + bss_size - anon_start;
                    mmap((void*)anon_start, anon_size, prot, MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, -1, 0);
                }
            }
        }
    }

    // Look for PT_DYNAMIC, PT_TLS, PT_GNU_RELRO, and PT_GNU_EH_FRAME
    for (size_t i = 0; i < result->phnum; i++) {
        if (result->phdrs[i].p_type == PT_DYNAMIC) {
            result->dynamic = (Elf64_Dyn *)(result->load_bias + result->phdrs[i].p_vaddr);
        } else if (result->phdrs[i].p_type == PT_TLS) {
            result->has_tls = true;
            result->tls_template = result->load_bias + result->phdrs[i].p_vaddr;
            result->tls_filesz = result->phdrs[i].p_filesz;
            result->tls_memsz = result->phdrs[i].p_memsz;
            result->tls_align = result->phdrs[i].p_align;
        } else if (result->phdrs[i].p_type == PT_GNU_RELRO) {
            result->relro_start = result->phdrs[i].p_vaddr;
            result->relro_size = result->phdrs[i].p_memsz;
        } else if (result->phdrs[i].p_type == PT_GNU_EH_FRAME) {
            result->eh_frame_start = result->phdrs[i].p_vaddr;
            result->eh_frame_size = result->phdrs[i].p_memsz;
        }
    }

    result->entry = result->ehdr.e_entry + result->load_bias;
    
    if (result->dynamic) {
        for (Elf64_Dyn *d = result->dynamic; d->d_tag != DT_NULL; d++) {
            switch (d->d_tag) {
                case DT_PLTGOT: result->pltgot = (uintptr_t *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_STRTAB: result->strtab = (const char *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_SYMTAB: result->symtab = (Elf64_Sym *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_RELA: result->rela = (Elf64_Rela *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_RELASZ: result->rela_count = d->d_un.d_val / sizeof(Elf64_Rela); break;
                case DT_JMPREL: result->jmprel = (Elf64_Rela *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_PLTRELSZ: result->pltrel_count = d->d_un.d_val / sizeof(Elf64_Rela); break;
                case DT_HASH:
                    result->hash = (uint32_t *)(d->d_un.d_ptr + result->load_bias);
                    if (!result->symtab_count) { // GNU hash might have set it
                        result->symtab_count = result->hash[1]; // nchain
                    }
                    break;
                case DT_GNU_HASH:
                    result->gnu_hash = (uint32_t *)(d->d_un.d_ptr + result->load_bias);
                    result->gnu_nbuckets = result->gnu_hash[0];
                    result->gnu_symndx = result->gnu_hash[1];
                    result->gnu_maskwords = result->gnu_hash[2];
                    result->gnu_shift2 = result->gnu_hash[3];
                    result->gnu_bloom = (const uint64_t *)(result->gnu_hash + 4);
                    result->gnu_buckets = (const uint32_t *)(result->gnu_bloom + result->gnu_maskwords);
                    result->gnu_chain = (const uint32_t *)(result->gnu_buckets + result->gnu_nbuckets);
                    
                    // Approximate symtab_count from GNU Hash chain
                    // The chain array has an entry for every symbol starting from gnu_symndx.
                    // To find the max index, we could walk the buckets and chains, but 
                    // practically we can find the maximum bucket index.
                    // Let's just find the max bucket and chain...
                    {
                        uint32_t max_sym = result->gnu_symndx;
                        for (uint32_t b = 0; b < result->gnu_nbuckets; b++) {
                            uint32_t symidx = result->gnu_buckets[b];
                            if (symidx == 0) continue;
                            if (symidx > max_sym) max_sym = symidx;
                            while ((result->gnu_chain[max_sym - result->gnu_symndx] & 1) == 0) {
                                max_sym++;
                            }
                        }
                        // max_sym is the index of the last symbol. The count is max_sym + 1
                        if (max_sym > 0 && (max_sym + 1) > result->symtab_count) {
                            result->symtab_count = max_sym + 1;
                        }
                    }
                    break;
                case DT_INIT: result->init_func = d->d_un.d_ptr + result->load_bias; break;
                case DT_INIT_ARRAY: result->init_array = (uintptr_t *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_INIT_ARRAYSZ: result->init_array_count = d->d_un.d_val / sizeof(uintptr_t); break;
                case DT_FINI: result->fini_func = d->d_un.d_ptr + result->load_bias; break;
                case DT_FINI_ARRAY: result->fini_array = (uintptr_t *)(d->d_un.d_ptr + result->load_bias); break;
                case DT_FINI_ARRAYSZ: result->fini_array_count = d->d_un.d_val / sizeof(uintptr_t); break;
            }
        }
        
        for (Elf64_Dyn *d = result->dynamic; d->d_tag != DT_NULL; d++) {
            if (d->d_tag == DT_SONAME) {
                result->soname = strdup(result->strtab + d->d_un.d_val);
            }
        }
    }

    result->phdr_addr = result->ehdr.e_phoff;
    for (size_t i = 0; i < result->phnum; i++) {
        if (result->phdrs[i].p_type == PT_LOAD) {
            if (result->ehdr.e_phoff >= result->phdrs[i].p_offset && result->ehdr.e_phoff < result->phdrs[i].p_offset + result->phdrs[i].p_filesz) {
                result->phdr_addr = result->phdrs[i].p_vaddr + (result->ehdr.e_phoff - result->phdrs[i].p_offset);
                break;
            }
        }
    }
    result->phdr_addr += result->load_bias;

    result->state = OBJ_MAPPED;
    aether_log(DBG_LOAD, "Mapped %s (bias: 0x%lx)", result->name, result->load_bias);
    
    extern void aether_dl_runtime_resolve_trampoline(void);
    if (result->pltgot) {
        result->pltgot[1] = (uintptr_t)result;
        result->pltgot[2] = (uintptr_t)aether_dl_runtime_resolve_trampoline;
    }

    // Removed load_dependencies(result); to allow caller to set visibility first

    close(fd);
    return result;
}

// Aether is currently single-threaded, but we define a critical section
// for loader operations to prepare for future multi-threading support.
void loader_lock(void) {
    // Acquire mutex (no-op for now)
}

void loader_unlock(void) {
    // Release mutex (no-op for now)
}
