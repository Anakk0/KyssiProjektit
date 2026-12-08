CC=gcc
CFLAGS=-Wall -Werror -Wextra -std=gnu11 -O2 -pthread
PROGS=pzip punzip
all: $(PROGS)
%: %.c
	$(CC) $(CFLAGS) -o $@ $<
clean:
	rm -f $(PROGS)
