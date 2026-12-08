# Käytettävä kääntäjä, varoitukset ja POSIX-säikeiden kirjasto.
CC=gcc
CFLAGS=-Wall -Werror -Wextra -std=gnu11 -O2 -pthread

# Rinnakkaisen pakkaajan ja purkajan ohjelmat.
PROGS=pzip punzip

# Rakenna kaikki ohjelmat oletustavoitteella.
all: $(PROGS)

# Jokainen nimi käännetään samannimisestä .c-tiedostosta.
%: %.c
	$(CC) $(CFLAGS) -o $@ $<

# Poista käännetyt ohjelmat.
clean:
	rm -f $(PROGS)
