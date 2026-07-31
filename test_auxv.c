#include <sys/auxv.h>
#include <stdio.h>
int main() { printf("%lu\n", getauxval(AT_HWCAP)); return 0; }
