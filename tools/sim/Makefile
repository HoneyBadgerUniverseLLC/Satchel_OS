# Host simulator: build a tools/sdk app as a native desktop binary against
# the same ABI and the same core/gfx.c + core/mixer.c the firmware links.
#
#   make APP=plasma            build and run (screenshot -> shots/plasma.png)
#   make APP=hello             text app; output on stdout
#   make APP=plasma run=0      just build
#   make APP=plasma SDL=1      optional SDL2 viewer -> build/plasma-sdl
#   MAPP_AUTOQUIT_MS=2000 ...  override the virtual-key timeout
#
# Headless by design: no SDL, no window. The virtual key lands after
# MAPP_AUTOQUIT_MS so the app's loop can run its course and exit.

CC ?= cc
APP ?= plasma
# Set APP_SRC to build a source file outside tools/sdk (Hub app templates).
APP_SRC ?=
run ?= 1
CFLAGS ?= -O2 -g -Wall -Wextra -Wshadow -Wundef -Werror
CPPFLAGS += -I../../picocalc/src -I.
LDLIBS := -lz

CORE := ../../picocalc/src/core/gfx.c \
        ../../picocalc/src/core/mixer.c

SDL ?= 0
ifeq ($(SDL),1)
SDL_CONFIG ?= sdl2-config
SDL_CFLAGS := $(shell $(SDL_CONFIG) --cflags 2>/dev/null || pkg-config --cflags sdl2)
SDL_LIBS := $(shell $(SDL_CONFIG) --libs 2>/dev/null || pkg-config --libs sdl2)
ifeq ($(strip $(SDL_CFLAGS)),)
$(error SDL2 development files not found; install SDL2 or set SDL_CONFIG)
endif
CPPFLAGS += -DSIM_SDL_VIEWER=1 $(SDL_CFLAGS)
LDLIBS += $(SDL_LIBS)
VIEWER_SRC := sdl_view.c
BIN := build/$(APP)-sdl
else
VIEWER_SRC :=
BIN := build/$(APP)
endif

.PHONY: all clean test-keys test-sdl

all: $(BIN)
	@if [ "$(run)" = "1" ]; then ./$(BIN); fi

APP_SOURCE := $(if $(APP_SRC),$(APP_SRC),../sdk/$(APP).c)

$(BIN): runtime.c $(APP_SOURCE) $(CORE) ../../picocalc/src/mapp.h $(VIEWER_SRC) $(if $(VIEWER_SRC),sdl_view.h)
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ runtime.c $(VIEWER_SRC) $(APP_SOURCE) $(CORE) $(LDLIBS)

test-keys:
	@sh test_keys.sh

test-sdl:
	@sh test_sdl.sh

clean:
	rm -rf build shots
