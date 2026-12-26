#include "format_api.h"
#include "aether_elf.h"
#include "loader_string.h"
#include "loader.h"
#include "instrumentation/stats.h"
#include "elf_priv.h"

uint32_t sysv_hash(const char *name) {
    uint32_t h = 0, g;
    while (*name) {
        h = (h << 4) + *name++;
        if ((g = h & 0xf0000000)) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

uint32_t aether_gnu_hash(const char *name) {
    uint32_t h = 5381;
    for (unsigned char c = *name; c != '\0'; c = *++name)
        h = h * 33 + c;
    return h;
}

int format_get_symbol(struct loaded_object *obj, size_t index, loader_sym_t *sym_out) {
    struct elf64_format_priv *priv = obj->format_priv;
    if (!priv || !priv->symtab || index >= priv->symtab_count) return -1;
    Elf64_Sym *s = &priv->symtab[index];
    sym_out->name = priv->strtab + s->st_name;
    sym_out->value = s->st_value;
    sym_out->size = s->st_size;
    sym_out->info = s->st_info;
    sym_out->other = s->st_other;
    sym_out->shndx = s->st_shndx;
    return 0;
}

int format_lookup_symbol(struct loaded_object *obj, const char *name, uint32_t sysv_h, uint32_t gnu_h, loader_sym_t *sym_out, size_t *probes, int require_default) {
    struct elf64_format_priv *priv = obj->format_priv;
    if (!priv || !priv->symtab || !priv->strtab) return -1;

    if (priv->gnu_hash) {
        if (priv->gnu_nbuckets == 0) return -1;
        uint32_t bucket = gnu_h % priv->gnu_nbuckets;
        uint32_t word_idx = (gnu_h / 64) % priv->gnu_maskwords;
        uint64_t mask = (1ULL << (gnu_h % 64)) | (1ULL << ((gnu_h >> priv->gnu_shift2) % 64));
        uint64_t word = priv->gnu_bloom[word_idx];
        if ((word & mask) != mask) {
            if (probes) (*probes)++;
            stats_record_gnu_hash(obj->ctx, 1, 0);
            return -1;
        }
        
        uint32_t symidx = priv->gnu_buckets[bucket];
        if (symidx == 0) {
            stats_record_gnu_hash(obj->ctx, 0, 0);
            return -1;
        }
        
        const uint32_t *hasharr = &priv->gnu_chain[symidx - priv->gnu_symndx];
        uint32_t hash_val;
        size_t bucket_probes = 0;
        do {
            if (probes) (*probes)++;
            bucket_probes++;
            hash_val = *hasharr++;
            if ((hash_val | 1) == (gnu_h | 1)) {
                Elf64_Sym *sym = &priv->symtab[symidx];
                if (sym->st_shndx != SHN_UNDEF) {
                    if (!require_default || ELF64_ST_VISIBILITY(sym->st_other) == STV_DEFAULT) {
                        if (!require_default || (ELF64_ST_BIND(sym->st_info) == STB_GLOBAL || ELF64_ST_BIND(sym->st_info) == STB_WEAK)) {
                            const char *sym_name = priv->strtab + sym->st_name;
                            if (loader_strcmp(sym_name, name) == 0) {
                                stats_record_gnu_hash(obj->ctx, 0, bucket_probes);
                                return format_get_symbol(obj, symidx, sym_out);
                            }
                        }
                    }
                }
            }
            symidx++;
        } while ((hash_val & 1) == 0);
        stats_record_gnu_hash(obj->ctx, 0, bucket_probes);
        
    } else if (priv->hash) {
        uint32_t nbuckets = priv->hash[0];
        uint32_t *buckets = &priv->hash[2];
        uint32_t *chains = &buckets[nbuckets];
        if (nbuckets == 0) return -1;
        
        for (uint32_t i = buckets[sysv_h % nbuckets]; i != 0; i = chains[i]) {
            if (probes) (*probes)++;
            Elf64_Sym *sym = &priv->symtab[i];
            if (sym->st_shndx == SHN_UNDEF) continue;
            if (require_default && ELF64_ST_VISIBILITY(sym->st_other) != STV_DEFAULT) continue;
            if (require_default && ELF64_ST_BIND(sym->st_info) != STB_GLOBAL && ELF64_ST_BIND(sym->st_info) != STB_WEAK) continue;
            if (!require_default && ELF64_ST_VISIBILITY(sym->st_other) == STV_HIDDEN) continue;
            
            const char *sym_name = priv->strtab + sym->st_name;
            if (loader_strcmp(sym_name, name) == 0) {
                return format_get_symbol(obj, i, sym_out);
            }
        }
    }
    return -1;
}
