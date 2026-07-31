#include "aether.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

char exec_dir[PATH_MAX];

int resolve_path(const char *needed_name, char *resolved_path) {
    snprintf(resolved_path, PATH_MAX, "%s/%s", exec_dir, needed_name);
    if (access(resolved_path, F_OK) == 0) return 0;
    
    snprintf(resolved_path, PATH_MAX, "/lib64/%s", needed_name);
    if (access(resolved_path, F_OK) == 0) return 0;
    
    snprintf(resolved_path, PATH_MAX, "/usr/lib64/%s", needed_name);
    if (access(resolved_path, F_OK) == 0) return 0;
    
    snprintf(resolved_path, PATH_MAX, "%s", needed_name);
    if (access(resolved_path, F_OK) == 0) return 0;
    
    return -1;
}

void load_dependencies(struct loaded_object *obj) {
    if (!obj->dynamic) return;

    size_t needed_count = 0;
    for (Elf64_Dyn *d = obj->dynamic; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_NEEDED) needed_count++;
    }
    
    if (needed_count > 0) {
        obj->needed = malloc(needed_count * sizeof(struct loaded_object*));
        obj->needed_count = 0;

        for (Elf64_Dyn *d = obj->dynamic; d->d_tag != DT_NULL; d++) {
            if (d->d_tag == DT_NEEDED) {
                const char *needed_name = obj->strtab + d->d_un.d_val;
                
                struct loaded_object *dep = find_object_by_name(needed_name);
                if (!dep) {
                    char resolved_path[PATH_MAX];
                    if (resolve_path(needed_name, resolved_path) == 0) {
                        dep = load_elf(resolved_path);
                        if (dep && !dep->soname) {
                            dep->soname = strdup(needed_name);
                        }
                        if (dep) {
                            dep->visibility = obj->visibility;
                            load_dependencies(dep);
                        }
                    } else {
                        fprintf(stderr, "Could not resolve dependency: %s\n", needed_name);
                    }
                } else {
                    dep->refcount++;
                    if (obj->visibility == VIS_GLOBAL && dep->visibility == VIS_LOCAL) {
                        dep->visibility = VIS_GLOBAL;
                    }
                }
                
                if (dep) {
                    obj->needed[obj->needed_count++] = dep;
                }
            }
        }
    }
}

void print_tree(struct loaded_object *obj, int depth) {
    for (int i = 0; i < depth; i++) printf("  ");
    printf("└── %s\n", obj->soname ? obj->soname : obj->name);
    for (size_t i = 0; i < obj->needed_count; i++) {
        print_tree(obj->needed[i], depth + 1);
    }
}
