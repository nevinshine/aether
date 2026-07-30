extern int global_val;
int final_val = 0;

__attribute__((constructor))
void libA_init(void) {
    final_val = global_val * 2;
}

int get_final(void) {
    return final_val;
}
