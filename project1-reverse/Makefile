# Käytettävä kääntäjä ja yhteiset varoitus-/optimitukset.
CC=gcc
CFLAGS=-Wall -Werror -Wextra -std=gnu11 -O2

# Oletustavoite rakentaa reverse-ohjelma.
all: reverse
reverse: reverse.c
	$(CC) $(CFLAGS) -o $@ $<

# Poista käännetty ohjelma.
clean:
	rm -f reverse
