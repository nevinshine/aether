#include "aether.h"
#include "debug.h"
#include "platform_api.h"
#include "loader_format.h"
#include "loader_mem.h"

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

char exec_dir[PATH_MAX];

int resolve_path(const char *needed_name, char *resolved_path) {
    int fd;
    loader_snprintf(resolved_path, PATH_MAX, "%s/%s", exec_dir, needed_name);
    fd = host_file_open(resolved_path, O_RDONLY, 0); if (fd >= 0) { host_file_close(fd); return 0; }
    
    loader_snprintf(resolved_path, PATH_MAX, "/lib64/%s", needed_name);
    fd = host_file_open(resolved_path, O_RDONLY, 0); if (fd >= 0) { host_file_close(fd); return 0; }
    
    loader_snprintf(resolved_path, PATH_MAX, "/usr/lib64/%s", needed_name);
    fd = host_file_open(resolved_path, O_RDONLY, 0); if (fd >= 0) { host_file_close(fd); return 0; }
    
    loader_snprintf(resolved_path, PATH_MAX, "%s", needed_name);
    fd = host_file_open(resolved_path, O_RDONLY, 0); if (fd >= 0) { host_file_close(fd); return 0; }
    
    return -1;
}

void load_dependencies(loader_context_t *ctx, struct loaded_object *root) {
    (void)root;
    ctx->graph.state = GRAPH_DISCOVERING;

    size_t head = 0;
    while (head < ctx->graph.object_count) {
        struct loaded_object *obj = ctx->graph.objects[head++];
        if (!obj->dynamic) {
            if (obj->state < OBJ_DEPENDENCIES_LOADED) {
                obj->dependency_graph_complete = true;
                loader_object_transition(obj, OBJ_DEPENDENCIES_LOADED);
            }
            continue;
        }
        if (obj->state >= OBJ_DEPENDENCIES_LOADED) continue;
        
        aether_assert(obj->state >= OBJ_DYNAMIC_PARSED);

        size_t needed_count = format_get_needed_count(obj);
        if (needed_count > 0) {
            obj->needed = loader_perm_alloc(ctx, ALLOC_DEPENDENCY, needed_count * sizeof(struct loaded_object*));
            obj->needed_count = 0;

            for (size_t i = 0; i < needed_count; i++) {
                const char *needed_name = format_get_needed(obj, i);

                struct loaded_object *dep = loader_graph_lookup(&ctx->graph, needed_name);
                if (!dep) {
                    char resolved_path[PATH_MAX];
                    if (resolve_path(needed_name, resolved_path) == 0) {
                        dep = load_elf(ctx, resolved_path); // appends to graph->objects
                        if (dep && !dep->soname) {
                            dep->soname = loader_perm_strdup(ctx, ALLOC_STRING, needed_name);
                        }
                        if (dep) {
                            dep->visibility = obj->visibility;
                        }
                    } else {
                        loader_fprintf(HOST_STDERR, "Could not resolve dependency: %s\n", needed_name);
                    }
                } else {
                    // (Internal graph edges track this dependency, so no external refcount bump needed)
                    if (obj->visibility == VIS_GLOBAL && dep->visibility == VIS_LOCAL) {
                        dep->visibility = VIS_GLOBAL;
                    }
                }

                if (dep) {
                    obj->needed[obj->needed_count++] = dep;
                    loader_graph_add_dependency(&ctx->graph, obj, dep);
                }
            }
        }
        
        obj->dependency_graph_complete = true;
        loader_object_transition(obj, OBJ_DEPENDENCIES_LOADED);
    }
    ctx->graph.state = GRAPH_DISCOVERED;
}

void print_tree(struct loaded_object *obj, int depth) {
    for (int i = 0; i < depth; i++) loader_printf("  ");
    loader_printf("└── %s\n", obj->soname ? obj->soname : obj->name);
    for (size_t i = 0; i < obj->needed_count; i++) {
        print_tree(obj->needed[i], depth + 1);
    }
}
