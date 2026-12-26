#ifndef AETHER_LINUX_SYSCALL_COMMON_H
#define AETHER_LINUX_SYSCALL_COMMON_H

#include "config.h"

#ifdef AETHER_ARCH_X86_64
#include "syscall_x86_64.h"
#elif defined(AETHER_ARCH_I386)
#include "syscall_i386.h"
#else
#error "Unsupported architecture for Linux syscalls"
#endif

#endif
