CC = gcc
CFLAGS = -Wall -Wextra -g -Iinclude

SRCS = src/elf.c tools/tiny-readelf.c
OBJS = $(SRCS:.c=.o)
TARGET = tools/tiny-readelf

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
