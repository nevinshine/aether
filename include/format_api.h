#ifndef AETHER_FORMAT_API_H
#define AETHER_FORMAT_API_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "loader_context.h"

// Opaque handles to file headers
typedef struct format_ehdr_opaque *format_ehdr_t;
typedef struct format_phdr_opaque *format_phdr_t;
typedef struct format_dynamic_opaque *format_dynamic_t;

// Unified Symbol
typedef struct {
    const char *name;
    uint64_t value;
    uint64_t size;
    uint8_t  info;
    uint8_t  other;
    uint16_t shndx;
} loader_sym_t;

// Symbol attribute helpers
#define LOADER_SYM_BIND(info)          ((info) >> 4)
#define LOADER_SYM_TYPE(info)          ((info) & 0xf)

#define LOADER_STB_LOCAL  0
#define LOADER_STB_GLOBAL 1
#define LOADER_STB_WEAK   2

#define LOADER_STT_NOTYPE 0
#define LOADER_STT_OBJECT 1
#define LOADER_STT_FUNC   2
#define LOADER_STT_GNU_IFUNC 10

#define LOADER_SYMBOL_IS_GLOBAL(sym)   (LOADER_SYM_BIND((sym)->info) == LOADER_STB_GLOBAL)
#define LOADER_SYMBOL_IS_WEAK(sym)     (LOADER_SYM_BIND((sym)->info) == LOADER_STB_WEAK)
#define LOADER_SYMBOL_IS_IFUNC(sym)    (LOADER_SYM_TYPE((sym)->info) == LOADER_STT_GNU_IFUNC)

// Unified Relocation
typedef struct {
    uint32_t type;
    uint32_t sym;
    uint64_t offset;
    int64_t addend;
    bool has_explicit_addend;
    uint32_t flags; // for RELRO, lazy binding, PLT, IFUNC, and TLS
} loader_reloc_t;

struct loaded_object;

// Format Interface
int format_map_object(loader_context_t *ctx, struct loaded_object *obj, const char *path);
int format_parse_dynamic(loader_context_t *ctx, struct loaded_object *obj);
int format_get_symbol(struct loaded_object *obj, size_t index, loader_sym_t *sym_out);
int format_lookup_symbol(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, loader_sym_t *sym_out, size_t *probes, int require_default);
size_t format_get_reloc_count(struct loaded_object *obj, int is_plt);
int format_get_reloc(struct loaded_object *obj, size_t index, int is_plt, loader_reloc_t *reloc_out);

size_t format_get_needed_count(struct loaded_object *obj);
const char *format_get_needed(struct loaded_object *obj, size_t index);

void format_destroy_object(loader_context_t *ctx, struct loaded_object *obj);

#endif // AETHER_FORMAT_API_H
