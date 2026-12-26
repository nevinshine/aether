#include "format_api.h"
#include "aether_elf.h"
#include "loader_string.h"
#include "loader_mem.h"
#include "loader.h"
#include "elf_priv.h"

int format_parse_dynamic(loader_context_t *ctx, struct loaded_object *obj) {
    if (!obj->dynamic) return 0;
    
    Elf64_Dyn *d = (Elf64_Dyn *)obj->dynamic;
    struct elf64_format_priv *priv = loader_perm_alloc(ctx, ALLOC_OBJECT, sizeof(struct elf64_format_priv));
    loader_memset(priv, 0, sizeof(*priv));
    obj->format_priv = priv;

    for (; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_NEEDED) {
            priv->needed_count++;
        }
    }
    
    if (priv->needed_count > 0) {
        priv->needed_names = loader_perm_alloc(ctx, ALLOC_DEPENDENCY, priv->needed_count * sizeof(const char *));
    }
    
    d = (Elf64_Dyn *)obj->dynamic;
    size_t needed_idx = 0;

    for (; d->d_tag != DT_NULL; d++) {
        switch (d->d_tag) {
            case DT_STRTAB: priv->strtab = (const char *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_STRSZ:  priv->strtab_sz = d->d_un.d_val; break;
            case DT_SYMTAB: priv->symtab = (Elf64_Sym *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_HASH:   priv->hash = (uint32_t *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_GNU_HASH: {
                priv->gnu_hash = (uint32_t *)(d->d_un.d_ptr + obj->load_bias);
                priv->gnu_nbuckets = priv->gnu_hash[0];
                priv->gnu_symndx = priv->gnu_hash[1];
                priv->gnu_maskwords = priv->gnu_hash[2];
                priv->gnu_shift2 = priv->gnu_hash[3];
                priv->gnu_bloom = (const uint64_t *)&priv->gnu_hash[4];
                priv->gnu_buckets = (const uint32_t *)&priv->gnu_bloom[priv->gnu_maskwords];
                priv->gnu_chain = &priv->gnu_buckets[priv->gnu_nbuckets];
                break;
            }
            case DT_RELA:    priv->rela = (Elf64_Rela *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_RELASZ:  priv->rela_count = d->d_un.d_val / sizeof(Elf64_Rela); break;
            case DT_JMPREL:  priv->jmprel = (Elf64_Rela *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_PLTRELSZ:priv->pltrel_count = d->d_un.d_val / sizeof(Elf64_Rela); break;
            case DT_PLTGOT:  obj->pltgot = (uintptr_t *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_INIT:    obj->init_func = (uintptr_t)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_FINI:    obj->fini_func = (uintptr_t)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_INIT_ARRAY: obj->init_array = (uintptr_t *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_INIT_ARRAYSZ: obj->init_array_count = d->d_un.d_val / sizeof(uintptr_t); break;
            case DT_FINI_ARRAY: obj->fini_array = (uintptr_t *)(d->d_un.d_ptr + obj->load_bias); break;
            case DT_FINI_ARRAYSZ: obj->fini_array_count = d->d_un.d_val / sizeof(uintptr_t); break;
        }
    }
    
    d = (Elf64_Dyn *)obj->dynamic;
    for (; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_NEEDED) {
            priv->needed_names[needed_idx++] = priv->strtab + d->d_un.d_val;
        } else if (d->d_tag == DT_SONAME) {
            obj->soname = loader_perm_strdup(ctx, ALLOC_STRING, priv->strtab + d->d_un.d_val);
        }
    }
    
    if (priv->hash) {
        priv->symtab_count = priv->hash[1];
    } else if (priv->gnu_hash) {
        uint32_t max_sym = priv->gnu_symndx;
        for (uint32_t i = 0; i < priv->gnu_nbuckets; i++) {
            if (priv->gnu_buckets[i] > max_sym) {
                max_sym = priv->gnu_buckets[i];
            }
        }
        if (max_sym >= priv->gnu_symndx) {
            uint32_t symidx = max_sym;
            while ((priv->gnu_chain[symidx - priv->gnu_symndx] & 1) == 0) {
                symidx++;
            }
            priv->symtab_count = symidx + 1;
        }
    }

    return 0;
}

size_t format_get_needed_count(struct loaded_object *obj) {
    struct elf64_format_priv *priv = obj->format_priv;
    return priv ? priv->needed_count : 0;
}

const char *format_get_needed(struct loaded_object *obj, size_t index) {
    struct elf64_format_priv *priv = obj->format_priv;
    if (!priv || index >= priv->needed_count) return NULL;
    return priv->needed_names[index];
}

void format_destroy_object(loader_context_t *ctx, struct loaded_object *obj) {
    (void)ctx;
    (void)obj;
}
