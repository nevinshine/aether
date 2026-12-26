#include "format_api.h"
#include "aether_elf.h"
#include "loader_string.h"
#include "loader.h"
#include "elf_priv.h"

int format_get_symbol(struct loaded_object *obj, size_t index, loader_sym_t *sym_out) {
    struct elf32_format_priv *priv = obj->format_priv;
    if (!priv || !priv->symtab || index >= priv->symtab_count) return -1;
    
    Elf32_Sym *sym = &((Elf32_Sym *)priv->symtab)[index];
    
    sym_out->name = priv->strtab ? priv->strtab + sym->st_name : "";
    sym_out->value = sym->st_value;
    sym_out->size = sym->st_size;
    sym_out->info = sym->st_info;
    sym_out->other = sym->st_other;
    sym_out->shndx = sym->st_shndx;
    
    return 0;
}

uint32_t elf32_gnu_hash(const char *name) {
    uint32_t h = 5381;
    for (unsigned char c = *name; c != '\0'; c = *++name) {
        h = h * 33 + c;
    }
    return h;
}

static uint32_t elf32_hash(const char *name) {
    uint32_t h = 0, g;
    while (*name) {
        h = (h << 4) + *name++;
        g = h & 0xf0000000;
        if (g) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

int format_lookup_symbol(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, loader_sym_t *sym_out, size_t *probes, int require_default) {
    (void)sysv_h;
    (void)gnu_h;
    (void)probes;
    (void)require_default;
    struct elf32_format_priv *priv = obj->format_priv;
    if (!priv) return -1;
    
    if (priv->gnu_nbuckets > 0 && priv->gnu_maskwords > 0) {
        uint32_t hash = elf32_gnu_hash(name);
        uint32_t nbuckets = priv->gnu_nbuckets;
        uint32_t symndx = priv->gnu_symndx;
        uint32_t maskwords = priv->gnu_maskwords;
        uint32_t shift2 = priv->gnu_shift2;
        const uint32_t *bloom = priv->gnu_bloom;
        const uint32_t *buckets = priv->gnu_buckets;
        const uint32_t *chain = priv->gnu_chain;

        uint32_t word = bloom[(hash / 32) % maskwords];
        uint32_t mask = (1 << (hash % 32)) | (1 << ((hash >> shift2) % 32));
        
        if ((word & mask) == mask) {
            uint32_t idx = buckets[hash % nbuckets];
            if (idx >= symndx) {
                const uint32_t *hasharr = &chain[idx - symndx];
                do {
                    if (((*hasharr ^ hash) >> 1) == 0) {
                        loader_sym_t s;
                        if (format_get_symbol(obj, idx, &s) == 0) {
                            if (loader_strcmp(s.name, name) == 0 && s.shndx != SHN_UNDEF) {
                                if (sym_out) *sym_out = s;
                                return 0;
                            }
                        }
                    }
                    idx++;
                } while ((*hasharr++ & 1) == 0);
            }
        }
    } else if (priv->hash && priv->hash[0] > 0) {
        uint32_t hash = elf32_hash(name);
        uint32_t nbuckets = priv->hash[0];
        uint32_t *buckets = &priv->hash[2];
        uint32_t *chain = &priv->hash[2 + nbuckets];
        
        for (uint32_t idx = buckets[hash % nbuckets]; idx != 0; idx = chain[idx]) {
            loader_sym_t s;
            if (format_get_symbol(obj, idx, &s) == 0) {
                if (loader_strcmp(s.name, name) == 0 && s.shndx != SHN_UNDEF) {
                    if (sym_out) *sym_out = s;
                    return 0;
                }
            }
        }
    }
    
    return -1;
}
