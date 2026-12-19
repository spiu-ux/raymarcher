# Сборка: make        -> программа ./raymarcher
#         make clean  -> удалить всё собранное

CC      = gcc
# _POSIX_C_SOURCE открывает POSIX-функции (потоки, sysconf) при строгом -std=c11
CFLAGS  = -std=c11 -O2 -Wall -Wextra -g -pthread -D_POSIX_C_SOURCE=200809L \
          $(shell sdl2-config --cflags)
LDLIBS  = $(shell sdl2-config --libs) -lm -pthread

ASM     = nasm
ASFLAGS = -f elf64 -g

SRC     = $(wildcard src/*.c)
ASMSRC  = $(wildcard src/*.asm)
OBJ     = $(patsubst src/%.c,build/%.o,$(SRC)) $(patsubst src/%.asm,build/%.o,$(ASMSRC))

raymarcher: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.c src/*.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

# Ассемблерные файлы собирает NASM
build/%.o: src/%.asm | build
	$(ASM) $(ASFLAGS) -o $@ $<

build:
	mkdir -p build

clean:
	rm -rf build raymarcher

.PHONY: clean
