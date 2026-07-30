#include "aether.h"
#include <stdio.h>

void initialize_object(struct loaded_object *obj) {
    if (obj->state >= OBJ_INITIALIZING) return;
    obj->state = OBJ_INITIALIZING;

    for (size_t i = 0; i < obj->needed_count; i++) {
        initialize_object(obj->needed[i]);
    }

    printf("Initializing: %s\n", obj->soname ? obj->soname : obj->name);

    if (obj->init_func) {
        printf("  -> DT_INIT\n");
        void (*init)(void) = (void (*)(void))obj->init_func;
        init();
    }

    for (size_t i = 0; i < obj->init_array_count; i++) {
        printf("  -> INIT_ARRAY[%zu]\n", i);
        void (*init)(void) = (void (*)(void))obj->init_array[i];
        init();
    }

    obj->state = OBJ_INITIALIZED;
}
