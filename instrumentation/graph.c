#include "instrumentation/graph.h"
#include "aether.h"
#include "loader_format.h"
#include "platform_api.h"


void graph_export_dot(loader_context_t *ctx) {
    
    
    
    const char *graph_path = host_getenv(ctx, "AETHER_DUMP_GRAPH");
    if (!graph_path) return;
    
    int f = host_file_open(graph_path, 01101, 0666);
    if (!f) return;
    
    loader_fprintf(f, "digraph deps {\n");
    loader_fprintf(f, "  node [shape=box, style=filled, fontname=\"Helvetica\"];\n");
    
    // Nodes
    for (size_t i = 0; i < ctx->graph.object_count; i++) {
        struct loaded_object *obj = ctx->graph.objects[i];
        
        const char *vis = (obj->visibility == VIS_GLOBAL) ? "GLOBAL" : "LOCAL";
        const char *tls = obj->has_tls ? "TLS" : "No TLS";
        size_t relocs = format_get_reloc_count(obj, 0) + format_get_reloc_count(obj, 1);
        
        // Count exports via Format API
        size_t exports = 0;
        for (size_t j = 0; ; j++) {
            loader_sym_t sym;
            if (format_get_symbol(obj, j, &sym) < 0) break;
            if (sym.shndx != 0 &&
                (LOADER_SYMBOL_IS_GLOBAL(&sym) ||
                 LOADER_SYMBOL_IS_WEAK(&sym))) {
                exports++;
            }
        }
        loader_fprintf(f, "  \"%s\" [label=\"%s\\n%s\\n%s\\nRelocs: %zu\\nExports: %zu\"];\n", 
                obj->name, obj->name, vis, tls, relocs, exports);
    }
    
    // Edges
    for (size_t i = 0; i < ctx->graph.object_count; i++) {
        struct loaded_object *obj = ctx->graph.objects[i];
        for (size_t j = 0; j < obj->needed_count; j++) {
            loader_fprintf(f, "  \"%s\" -> \"%s\" [label=\"DT_NEEDED\"];\n", obj->name, obj->needed[j]->name);
        }
    }
    
    loader_fprintf(f, "}\n");
    host_file_close(f);
}
