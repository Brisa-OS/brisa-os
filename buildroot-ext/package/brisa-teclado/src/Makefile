ESTACAO ?= ../../comum
PKG_CONFIG ?= pkg-config
override CFLAGS += -std=gnu99 -O2 -Wall -Wno-format-truncation -I$(ESTACAO) $(shell $(PKG_CONFIG) --cflags cairo cairo-xlib x11 xtst)
LIBS = $(shell $(PKG_CONFIG) --libs cairo cairo-xlib x11 xtst) -lm
brisa-teclado: brisa-teclado.c
	$(CC) $(CFLAGS) -o $@ brisa-teclado.c $(LIBS) $(LDFLAGS)
clean:
	rm -f brisa-teclado
