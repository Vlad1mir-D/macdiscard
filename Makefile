CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin

PROGS = macdiscard macdiscard2

all: $(PROGS)

macdiscard: macdiscard.c
	$(CC) $(CFLAGS) -o $@ $<

macdiscard2: macdiscard2.c
	$(CC) $(CFLAGS) -o $@ $< -lpthread

install: $(PROGS)
	install -d $(DESTDIR)$(BINDIR)
	install -m 755 $(PROGS) $(DESTDIR)$(BINDIR)

uninstall:
	rm -f $(addprefix $(DESTDIR)$(BINDIR)/,$(PROGS))

clean:
	rm -f $(PROGS)

.PHONY: all install uninstall clean
