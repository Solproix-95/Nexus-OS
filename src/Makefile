# Il desktop di Nexus OS. Si compila dentro la radice Alpine a 32 bit (vedi strumenti/2-desktop.sh).
VERSIONE = 0.2.7
LIB = cairo cairo-ft cairo-xlib x11 xext xcursor xrandr xrender xcomposite xdamage xfixes freetype2
CFLAGS = -std=gnu17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-format-truncation -fstack-protector-strong -D_FORTIFY_SOURCE=2 -DVERSIONE='"$(VERSIONE)"' $(shell pkg-config --cflags $(LIB))
O = $(USCITA)
OGG = $(patsubst %.c,$(O)/%.o,main.c guscio.c esplora.c blocco.c impostazioni.c attivita.c componenti.c virtuale.c tasti.c negozio.c vista.c testo.c sfondo.c file.c nx.c)
$(O)/nexus: $(OGG)
	$(CC) -Wl,--as-needed,-z,relro,-z,now -o $@ $^ $(shell pkg-config --libs $(LIB)) -lm
$(O)/%.o: %.c $(wildcard *.h) Makefile
	$(CC) $(CFLAGS) -c -o $@ $<
