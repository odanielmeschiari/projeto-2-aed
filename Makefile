CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Iinclude
SRC = main.c src/arvore.c src/abb.c src/avl.c src/rn.c src/lista.c src/item.c src/consulta.c

all: trabalho

trabalho: $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f trabalho

.PHONY: all clean
