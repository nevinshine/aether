
extern int global_val;
int final_val = 0;

__thread int tls_counter = 10;

__attribute__((constructor))
void libA_init(void) {
    final_val = global_val * 2;
    tls_counter++;
}

int get_final(void) {
    return tls_counter;
}
