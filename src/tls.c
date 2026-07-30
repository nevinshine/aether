#include "aether.h"
#include "tls.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <asm/prctl.h>

struct tcb {
    struct tcb *tcb;
};

static uint64_t orig_fs = 0;
static uint64_t guest_fs = 0;

void set_guest_fs(void) {
    if (guest_fs) syscall(SYS_arch_prctl, ARCH_SET_FS, guest_fs);
}

void set_host_fs(void) {
    if (orig_fs) syscall(SYS_arch_prctl, ARCH_SET_FS, orig_fs);
}

static inline size_t align_up(size_t val, size_t align) {
    if (align == 0) return val;
    return (val + align - 1) & ~(align - 1);
}

void allocate_tls_block(struct loaded_object **objects, size_t count) {
    size_t total_offset = 0;
    
    // 1. Compute TLS layout
    for (size_t i = 0; i < count; i++) {
        struct loaded_object *obj = objects[i];
        if (!obj->has_tls) continue;

        // Variant II TLS layout (x86-64): 
        // TLS block is placed *before* the thread pointer.
        total_offset = align_up(total_offset + obj->tls_memsz, obj->tls_align);
        obj->tls_offset = total_offset;
        
        printf("TLS: %s size=0x%zx align=0x%zx offset=0x%zx\n", 
               obj->name, obj->tls_memsz, obj->tls_align, obj->tls_offset);
    }

    if (total_offset == 0) {
        // Even if no TLS, we need a basic TCB for %fs:0 to work
        total_offset = 16; 
    }

    // 2. Allocate static TLS block + TCB
    size_t alloc_size = align_up(total_offset + sizeof(struct tcb), 16);
    void *tls_block = mmap(NULL, alloc_size, PROT_READ | PROT_WRITE, 
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    
    if (tls_block == MAP_FAILED) {
        perror("mmap for TLS failed");
        exit(1);
    }

    struct tcb *tcb_ptr = (struct tcb *)((char *)tls_block + total_offset);

    // 3 & 4. Copy .tdata and zero .tbss
    for (size_t i = 0; i < count; i++) {
        struct loaded_object *obj = objects[i];
        if (!obj->has_tls) continue;

        void *dest = (char *)tcb_ptr - obj->tls_offset;
        memcpy(dest, (void *)obj->tls_template, obj->tls_filesz);
        memset((char *)dest + obj->tls_filesz, 0, obj->tls_memsz - obj->tls_filesz);
    }

    // 5. Build TCB
    tcb_ptr->tcb = tcb_ptr; // fs:0 must point to itself

    // Save the host's fs and store the guest's fs for later
    syscall(SYS_arch_prctl, ARCH_GET_FS, (unsigned long)&orig_fs);
    guest_fs = (unsigned long)tcb_ptr;
}

intptr_t tls_symbol_offset(struct loaded_object *obj, const Elf64_Sym *sym) {
    // The symbol's offset relative to the thread pointer (%fs)
    return (intptr_t)sym->st_value - (intptr_t)obj->tls_offset;
}
