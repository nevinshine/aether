# Aether v2 Makefile
# Requires PLATFORM and ARCH to be set.
# Example: make PLATFORM=linux ARCH=x86_64

ifndef PLATFORM
$(error PLATFORM is not set. Example: make PLATFORM=linux ARCH=x86_64)
endif

ifndef ARCH
$(error ARCH is not set. Example: make PLATFORM=linux ARCH=x86_64)
endif

CC ?= gcc
CFLAGS = -Wall -Wextra -g -Iinclude -Iruntime
LDFLAGS = -static-pie -Wl,--build-id=none

# Validate supported combinations
ifeq ($(PLATFORM)-$(ARCH),linux-x86_64)
    # Supported
    CFLAGS += -ffreestanding -fno-builtin
    LDFLAGS += -nostartfiles -nodefaultlibs -Wl,--no-dynamic-linker
    LIBS += -lgcc
else ifeq ($(PLATFORM)-$(ARCH),linux-i386)
    # Supported
    CFLAGS += -m32 -ffreestanding -fno-builtin
    LDFLAGS += -m32 -nostartfiles -nodefaultlibs -Wl,--no-dynamic-linker
    LIBS += -lgcc
    ifdef GLIBC32_ROOT
        CFLAGS += -isystem $(GLIBC32_ROOT)/usr/include
    endif
else ifeq ($(PLATFORM)-$(ARCH),atlas-i386)
    # Supported
    CFLAGS += -m32 -ffreestanding -fno-builtin
    LDFLAGS += -m32 -nostartfiles -nodefaultlibs -Wl,--no-dynamic-linker
    LIBS += -lgcc
else
    $(error Unsupported combination: PLATFORM=$(PLATFORM) ARCH=$(ARCH). Supported: linux-x86_64, linux-i386, atlas-i386)
endif


# Generate config.h
$(shell echo "#ifndef AETHER_CONFIG_H" > include/config.h)
$(shell echo "#define AETHER_CONFIG_H" >> include/config.h)
$(shell echo "#define AETHER_PLATFORM_$(shell echo $(PLATFORM) | tr a-z A-Z) 1" >> include/config.h)
$(shell echo "#define AETHER_ARCH_$(shell echo $(ARCH) | tr a-z A-Z) 1" >> include/config.h)
$(shell echo "#endif" >> include/config.h)

INSTR_SRC = instrumentation/trace.c instrumentation/stats.c instrumentation/profile.c instrumentation/graph.c instrumentation/instrumentation.c
INSTR_OBJ = $(INSTR_SRC:.c=.o)

CORE_SRC = 	core/loader.c \
	core/deps.c \
	core/symbols.c \
	core/relocate.c core/constructors.c core/tls.c core/dlfcn.c core/debug.c core/elf.c core/loader_context.c
CORE_OBJ = $(CORE_SRC:.c=.o) core/trampoline.o

RUNTIME_SRC = core/runtime/arena.c core/runtime/mem.c core/runtime/panic.c core/runtime/output.c core/runtime/format.c core/runtime/print.c runtime/boot.c
RUNTIME_OBJ = core/runtime/arena.o core/runtime/mem.o core/runtime/panic.o core/runtime/output.o core/runtime/format.o core/runtime/print.o runtime/boot.o

UTIL_SRC = core/util/memory.c core/util/string.c core/util/sort.c
UTIL_OBJ = $(UTIL_SRC:.c=.o)

ifeq ($(PLATFORM),linux)
PLATFORM_SRCS = platform/linux/platform.c \
				platform/linux/main.c
else ifeq ($(PLATFORM),atlas)
PLATFORM_SRCS = platform/atlas/platform.c \
				platform/atlas/main.c
else
$(error Unsupported PLATFORM: $(PLATFORM))
endif
PLATFORM_OBJ = $(PLATFORM_SRCS:.c=.o)

ifeq ($(PLATFORM),linux)
PLATFORM_OBJ += platform/$(PLATFORM)/entry.o
endif

ifeq ($(PLATFORM)-$(ARCH),atlas-i386)
PLATFORM_OBJ += platform/$(PLATFORM)/start.o
endif

ifeq ($(ARCH),x86_64)
FORMAT_SRC = format/elf64/map.c format/elf64/dynamic.c format/elf64/symbols.c format/elf64/reloc.c
ARCH_SRC = arch/x86_64/reloc.c
else ifeq ($(ARCH),i386)
FORMAT_SRC = format/elf32/map.c format/elf32/dynamic.c format/elf32/symbols.c format/elf32/reloc.c
ARCH_SRC = arch/i386/reloc.c
endif

FORMAT_OBJ = $(FORMAT_SRC:.c=.o)
ARCH_OBJ = $(ARCH_SRC:.c=.o)

OBJ = $(CORE_OBJ) $(INSTR_OBJ) $(PLATFORM_OBJ) $(RUNTIME_OBJ) $(UTIL_OBJ) $(FORMAT_OBJ) $(ARCH_OBJ)

all: aether aether-readelf examples

aether: $(OBJ)
	$(CC) $(CFLAGS) -fPIE $(LDFLAGS) -o $@ $^ $(LIBS)

core/%.o: core/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

core/runtime/%.o: core/runtime/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

../runtime/%.o: ../runtime/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

core/util/%.o: core/util/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

instrumentation/%.o: instrumentation/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

platform/$(PLATFORM)/%.o: platform/$(PLATFORM)/%.S
	$(CC) $(CFLAGS) -c $< -o $@

platform/$(PLATFORM)/%.o: platform/$(PLATFORM)/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

platform/$(PLATFORM)/%.o: platform/$(PLATFORM)/%.s
	$(CC) $(CFLAGS) -c $< -o $@

format/elf64/%.o: format/elf64/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

format/elf32/%.o: format/elf32/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

arch/$(ARCH)/%.o: arch/$(ARCH)/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

core/%.o: core/%.S
	$(CC) $(CFLAGS) -c $< -o $@

tools/aether-readelf: tools/tiny-readelf.c
	gcc -Wall -Wextra -g -Iinclude -o tools/aether-readelf tools/tiny-readelf.c

aether-readelf: tools/aether-readelf

examples:
	$(MAKE) -C examples

test: all
	@./tests/audit_architecture.sh
	@cd tests && for f in correctness/*.sh stress/*.sh fuzz/*.sh regression/*.sh; do \
		if [ -f "$$f" ]; then \
			echo "Running $$f"; \
			./$$f || exit 1; \
		fi \
	done

test-elf32: all
	@./tests/audit_architecture.sh
	@cd tests && ./test_static32.sh

clean:
	rm -f $(OBJ) aether tools/aether-readelf include/config.h
	@if [ -d examples ]; then $(MAKE) -C examples clean; fi
	rm -f tests/.test_* tests/a.out tests/lib*.so

.PHONY: all clean examples aether-readelf test
