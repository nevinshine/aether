#include "aether.h"
#include "debug.h"
#include "loader_format.h"
#include "tls.h"
#include "instrumentation/instrumentation.h"

void initialize_object(loader_context_t *ctx, struct loaded_object *obj) {
    if (obj->state != OBJ_RELOCATED) return;
    
    aether_assert(obj->reloc_state == RELOC_DONE);
    
    // We are running constructors
    // Wait, OBJ_CONSTRUCTED is when it's done. But what about during?
    // We can transition to OBJ_ACTIVE at the very end in aether_main? Or here?
    // User plan said: "constructors() -> OBJ_CONSTRUCTED".
    // I'll leave the state transition for later, but here I can just say it's starting.
    obj->ctor_state = CTOR_RUNNING;

    loader_printf("Initializing: %s\n", obj->soname ? obj->soname : obj->name);

    if (obj->init_func) {
        loader_printf("  -> DT_INIT\n");
        trace_instant(ctx, "constructor", "DT_INIT");
        void (*init)(void) = (void (*)(void))obj->init_func;
        init();
    }

    for (size_t i = 0; i < obj->init_array_count; i++) {
        loader_printf("  -> INIT_ARRAY[%zu]\n", i);
        trace_instant(ctx, "constructor", "INIT_ARRAY");
        void (*init_ptr)(void) = (void (*)(void))obj->init_array[i];
        set_guest_fs();
        init_ptr();
        set_host_fs();
    }

    obj->ctor_state = CTOR_DONE;
    loader_object_transition(obj, OBJ_CONSTRUCTED);
}
