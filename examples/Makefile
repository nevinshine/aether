CC = gcc
CFLAGS = -Wall -Wextra -g -I../include

all: aether-dyn

aether-dyn: aether-dyn.c libA.so libB.so
	$(CC) $(CFLAGS) -nostdlib -pie -fPIE -ftls-model=initial-exec -Wl,--hash-style=sysv -o $@ $< -L. -lA -Wl,-rpath,'$$ORIGIN'

libtiny.so: libtiny.c
	$(CC) -nostdlib -shared -fPIC -ftls-model=initial-exec -Wl,-soname,libtiny.so -Wl,--hash-style=sysv -o $@ $<

libA.so: libA.c libB.so
	$(CC) -nostdlib -shared -fPIC -ftls-model=initial-exec -Wl,-soname,libA.so -Wl,--hash-style=sysv -o $@ $< -L. -lB -Wl,-rpath,'$$ORIGIN'

libB.so: libB.c
	$(CC) -nostdlib -shared -fPIC -ftls-model=initial-exec -Wl,-soname,libB.so -Wl,--hash-style=sysv -o $@ $<

clean:
	rm -f aether-dyn libtiny.so libA.so libB.so

.PHONY: all clean
