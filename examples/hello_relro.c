extern void print_A(void);

// A pointer in the RELRO section pointing to print_A
void (* volatile relro_ptr)(void) = print_A;

int main() {
    // Attempting to write to relro_ptr should segfault!
    // We cast away volatile to write
    void (**p)(void) = (void (**)(void))&relro_ptr;
    *p = 0;
    return 1;
}
