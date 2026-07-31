CC = gcc
CFLAGS = -Wall -Wextra -g -Iinclude
LDFLAGS = -pie

INSTR_SRC = src/instrumentation/trace.c src/instrumentation/stats.c src/instrumentation/profile.c src/instrumentation/graph.c src/instrumentation/instrumentation.c
INSTR_OBJ = $(INSTR_SRC:.c=.o)
SRC = src/main.c src/loader.c src/deps.c src/symbols.c src/relocate.c src/constructors.c src/tls.c src/dlfcn.c src/debug.c
OBJ = $(SRC:.c=.o) src/trampoline.o $(INSTR_OBJ)

all: aether aether-readelf examples

aether: $(OBJ)
	$(CC) $(CFLAGS) -fPIE $(LDFLAGS) -o $@ $^

src/%.o: src/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

src/instrumentation/%.o: src/instrumentation/%.c
	$(CC) $(CFLAGS) -fPIE -c $< -o $@

src/%.o: src/%.s
	$(CC) $(CFLAGS) -c $< -o $@

tools/aether-readelf: tools/tiny-readelf.c
	$(CC) $(CFLAGS) -o $@ $^

aether-readelf: tools/aether-readelf

examples:
	$(MAKE) -C examples

clean:
	rm -f $(OBJ) aether tools/aether-readelf
	$(MAKE) -C examples clean

.PHONY: all clean examples aether-readelf
