#include "instrumentation/graph.h"
#include "aether.h"
#include <stdio.h>
#include <stdlib.h>

void graph_export_dot(void) {
    const char *graph_path = getenv("AETHER_DUMP_GRAPH");
    if (!graph_path) return;
    
    FILE *f = fopen(graph_path, "w");
    if (!f) return;
    
    fprintf(f, "digraph deps {\n");
    fprintf(f, "  node [shape=box, style=filled, fontname=\"Helvetica\"];\n");
    
    // Nodes
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
        
        const char *vis = (obj->visibility == VIS_GLOBAL) ? "GLOBAL" : "LOCAL";
        const char *tls = obj->has_tls ? "TLS" : "No TLS";
        size_t relocs = obj->rela_count + obj->pltrel_count; // approximation for display
        // We'll just show jmprel_count + some static relocations if we had them tracked easily
        
        // Count exports
        size_t exports = 0;
        if (obj->symtab) {
            for (size_t j = 0; j < obj->symtab_count; j++) {
                if (obj->symtab[j].st_shndx != 0 && 
                    (ELF64_ST_BIND(obj->symtab[j].st_info) == STB_GLOBAL || 
                     ELF64_ST_BIND(obj->symtab[j].st_info) == STB_WEAK)) {
                    exports++;
                }
            }
        }
        fprintf(f, "  \"%s\" [label=\"%s\\n%s\\n%s\\nRelocs: %zu\\nExports: %zu\"];\n", 
                obj->name, obj->name, vis, tls, relocs, exports);
    }
    
    // Edges
    for (size_t i = 0; i < ctx.object_count; i++) {
        struct loaded_object *obj = ctx.objects[i];
        for (size_t j = 0; j < obj->needed_count; j++) {
            fprintf(f, "  \"%s\" -> \"%s\" [label=\"DT_NEEDED\"];\n", obj->name, obj->needed[j]->name);
        }
    }
    
    fprintf(f, "}\n");
    fclose(f);
}
