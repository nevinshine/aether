CC = gcc
CFLAGS = -Wall -Wextra -g -I../include

all: aether-dyn

aether-dyn: aether-dyn.c libA.so libB.so
	$(CC) $(CFLAGS) -nostdlib -pie -fPIE -ftls-model=global-dynamic -mtls-dialect=gnu -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all -o $@ $< -L. -lA -lB -Wl,-rpath,'$$ORIGIN'

libtiny.so: libtiny.c
	$(CC) -nostdlib -shared -fPIC -Wl,-soname,libtiny.so -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all -o $@ $<

libA.so: libA.c libB.so
	$(CC) -nostdlib -shared -fPIC -ftls-model=global-dynamic -mtls-dialect=gnu -Wl,-soname,libA.so -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all -o $@ $< -L. -lB -Wl,-rpath,'$$ORIGIN'

libB.so: libB.c
	$(CC) -nostdlib -shared -fPIC -ftls-model=global-dynamic -mtls-dialect=gnu -Wl,-soname,libB.so -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all -o $@ $<

clean:
	rm -f aether-dyn libtiny.so libA.so libB.so

.PHONY: all clean
