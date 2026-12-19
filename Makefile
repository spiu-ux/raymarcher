# Сборка: make        -> программа ./raymarcher
#         make clean  -> удалить всё собранное

CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -g $(shell sdl2-config --cflags)
LDLIBS  = $(shell sdl2-config --libs) -lm

SRC     = $(wildcard src/*.c)
OBJ     = $(patsubst src/%.c,build/%.o,$(SRC))

raymarcher: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.c src/*.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

build:
	mkdir -p build

clean:
	rm -rf build raymarcher

.PHONY: clean
