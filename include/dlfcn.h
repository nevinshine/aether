#ifndef AETHER_DLFCN_H
#define AETHER_DLFCN_H

void *aether_dlopen(const char *filename, int flags);
void *aether_dlsym(void *handle, const char *symbol);
int aether_dlclose(void *handle);

// Standard RTLD flags (simplified)
#define RTLD_LAZY   1
#define RTLD_NOW    2
#define RTLD_GLOBAL 256
#define RTLD_LOCAL  0

#endif // AETHER_DLFCN_H
