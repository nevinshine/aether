int global_val = 21;
__thread int libB_tls_var = 100;

__attribute__((constructor))
void libB_init(void) {
    libB_tls_var++;
}

int get_libB_tls(void) {
    return libB_tls_var;
}
