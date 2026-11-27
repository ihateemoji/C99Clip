# C99Clip — minimal C99 CLAP soft clipper
#
#   make          build C99Clip.clap
#   make install  copy into ~/.clap
#   make clean    remove the binary

CC      ?= gcc
CFLAGS  ?= -O3 -fPIC -Wall -Wextra -std=c99
CFLAGS  += -Ithird_party/clap/include -Isrc
LDFLAGS ?= -shared -Wl,--version-script=export.map -lm -lX11

UNAME_S := $(shell uname -s)
ifneq (,$(filter FreeBSD OpenBSD NetBSD DragonFly,$(UNAME_S)))
CFLAGS  += -I/usr/local/include
LDFLAGS += -L/usr/local/lib
endif

SRC = src/clipper.c src/gui_x11.c
OUT = C99Clip.clap

.PHONY: all clean install

all: $(OUT)

$(OUT): $(SRC) src/clipper.h
	$(CC) $(CFLAGS) -o $(OUT) $(SRC) $(LDFLAGS)

install: $(OUT)
	mkdir -p "$(HOME)/.clap"
	cp -f $(OUT) "$(HOME)/.clap/C99Clip.clap"

clean:
	rm -f $(OUT)
