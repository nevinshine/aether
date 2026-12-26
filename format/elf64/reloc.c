#include "format_api.h"
#include "aether_elf.h"
#include "loader.h"
#include "elf_priv.h"

size_t format_get_reloc_count(struct loaded_object *obj, int is_plt) {
    struct elf64_format_priv *priv = obj->format_priv;
    if (!priv) return 0;
    return is_plt ? priv->pltrel_count : priv->rela_count;
}

int format_get_reloc(struct loaded_object *obj, size_t index, int is_plt, loader_reloc_t *reloc_out) {
    struct elf64_format_priv *priv = obj->format_priv;
    if (!priv) return -1;
    if (is_plt && index >= priv->pltrel_count) return -1;
    if (!is_plt && index >= priv->rela_count) return -1;
    
    Elf64_Rela *r = is_plt ? &priv->jmprel[index] : &priv->rela[index];
    reloc_out->offset = r->r_offset;
    reloc_out->addend = r->r_addend;
    reloc_out->type = ELF64_R_TYPE(r->r_info);
    reloc_out->sym = ELF64_R_SYM(r->r_info);
    reloc_out->has_explicit_addend = true;
    reloc_out->flags = 0;
    return 0;
}
