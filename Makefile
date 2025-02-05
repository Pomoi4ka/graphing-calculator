CFLAGS=-Wall -Wextra -std=c89 -pedantic -pipe -ggdb

main: main.c
	$(CC) $(CFLAGS) -o $@ $< -lSDL2 -lSDL2_ttf -lm

expr: expr.c
	$(CC) $(CFLAGS) -o $@ $< -lm
