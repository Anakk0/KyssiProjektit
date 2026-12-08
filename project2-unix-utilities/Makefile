CC=gcc
CFLAGS=-Wall -Werror -Wextra -std=gnu11 -O2
PROGS=my-cat my-grep my-zip my-unzip
all: $(PROGS)
%: %.c
	$(CC) $(CFLAGS) -o $@ $<
clean:
	rm -f $(PROGS)
