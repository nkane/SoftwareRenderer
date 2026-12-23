# Software Renderer - portable build (macOS / Linux / MinGW).
#
#   make            build the headless CLI (build/srender)
#   make test       build and run the unit tests
#   make sanitize   build and run the tests + a render under ASan/UBSan
#   make renders    render every lesson into build/renders/
#   make win32      cross-compile the Win32 front-end with mingw-w64
#   make clean

CC      ?= cc
CFLAGS  ?= -O2 -g
WARN    := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -Werror
LDLIBS  := -lm

BUILD   := build
CORE_SRC := src/core/image.c src/core/draw.c src/core/mesh.c src/core/render.c
CORE_HDR := $(wildcard src/core/*.h)

MINGW_CC ?= x86_64-w64-mingw32-gcc

.PHONY: all test sanitize renders win32 clean

all: $(BUILD)/srender

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/srender: src/cli/main.c $(CORE_SRC) $(CORE_HDR) | $(BUILD)
	$(CC) $(WARN) $(CFLAGS) -o $@ src/cli/main.c $(CORE_SRC) $(LDLIBS)

$(BUILD)/test_core: tests/test_core.c $(CORE_SRC) $(CORE_HDR) | $(BUILD)
	$(CC) $(WARN) $(CFLAGS) -o $@ tests/test_core.c $(CORE_SRC) $(LDLIBS)

test: $(BUILD)/test_core
	./$(BUILD)/test_core

SAN_FLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

sanitize: | $(BUILD)
	$(CC) $(WARN) $(SAN_FLAGS) -o $(BUILD)/test_core_san tests/test_core.c $(CORE_SRC) $(LDLIBS)
	$(CC) $(WARN) $(SAN_FLAGS) -o $(BUILD)/srender_san src/cli/main.c $(CORE_SRC) $(LDLIBS)
	./$(BUILD)/test_core_san
	./$(BUILD)/srender_san -l 1 -b scene -W 256 -H 256 -o $(BUILD)/san_l1.png
	./$(BUILD)/srender_san -l 2 -b scene -W 256 -H 256 -o $(BUILD)/san_l2.tga
	./$(BUILD)/srender_san -l 3 -b scene -W 256 -H 256 -o $(BUILD)/san_l3.png --depth $(BUILD)/san_depth.png

renders: $(BUILD)/srender
	mkdir -p $(BUILD)/renders
	./$(BUILD)/srender -l 1 -b knot  -o $(BUILD)/renders/lesson1-wireframe.png
	./$(BUILD)/srender -l 2 -b knot  -o $(BUILD)/renders/lesson2-random.png --random-colors
	./$(BUILD)/srender -l 2 -b scene -o $(BUILD)/renders/lesson2-flat.png
	./$(BUILD)/srender -l 3 -b scene -o $(BUILD)/renders/lesson3-zbuffer.png --depth $(BUILD)/renders/lesson3-depth.png

win32: | $(BUILD)
	$(MINGW_CC) -std=c11 -Wall -Wextra -Werror -O2 -mwindows -o $(BUILD)/srender_win32.exe \
		src/win32/win32_main.c $(CORE_SRC) -lgdi32 -luser32
	$(MINGW_CC) -std=c11 -Wall -Wextra -Werror -O2 -o $(BUILD)/srender.exe src/cli/main.c $(CORE_SRC)
	$(MINGW_CC) -std=c11 -Wall -Wextra -Werror -O2 -o $(BUILD)/test_core.exe tests/test_core.c $(CORE_SRC)

clean:
	rm -rf $(BUILD)
