# Käytettävä kääntäjä ja yhteiset varoitus-/optimitukset.
CC=gcc
CFLAGS=-Wall -Werror -Wextra -std=gnu11 -O2

# Kaikki tämän harjoituksen komentoohjelmat.
PROGS=my-cat my-grep my-zip my-unzip

# Rakenna kaikki ohjelmat oletustavoitteella.
all: $(PROGS)

# Jokainen nimi käännetään samannimisestä .c-tiedostosta.
%: %.c
	$(CC) $(CFLAGS) -o $@ $<

# Poista käännetyt ohjelmat.
clean:
	rm -f $(PROGS)
