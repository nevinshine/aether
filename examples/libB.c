int global_val = 0;

__attribute__((constructor))
void libB_init(void) {
    global_val = 21;
}
