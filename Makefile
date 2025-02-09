CLFAGS_PKGS!=pkg-config --cflags freetype2 glfw3 glew
CFLAGS=-Wall -Wextra -std=c99 -pedantic -pipe -ggdb $(CLFAGS_PKGS)
LIBS_PKGS!=pkg-config --libs glfw3 freetype2 glew
LIBS=$(LIBS_PKGS) -lm

SOURCES!=find src/ -name '*.c' -type f

.SUFFIXES: .c .o

build: $(SOURCES:.c=.o)
	$(CC) $(CFLAGS) -o build $(SOURCES:.c=.o) $(LIBS)

.c.o:
	$(CC) $(CFLAGS) -c -o $@ $<

main: main.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

expr: expr.c
	$(CC) $(CFLAGS) -o $@ $< -lm

gltext: gltext.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

tex: tex.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)
