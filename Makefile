# Сборка: make        -> программа ./raymarcher
#         make clean  -> удалить всё собранное

CC      = gcc
# _POSIX_C_SOURCE открывает POSIX-функции (потоки, sysconf) при строгом -std=c11
CFLAGS  = -std=c11 -O2 -Wall -Wextra -g -pthread -D_POSIX_C_SOURCE=200809L \
          $(shell sdl2-config --cflags)
LDLIBS  = $(shell sdl2-config --libs) -lm -pthread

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
