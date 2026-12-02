CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -O2
all: bgp
bgp: bgp.c
	$(CC) $(CFLAGS) -o $@ $<
clean:
	rm -f bgp
