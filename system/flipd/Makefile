CC ?= gcc
CFLAGS ?= -O2
override CFLAGS += -Wall -Wextra -Wno-unused-parameter
all: flipd
flipd: flipd.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<
install:
	install -D -m 755 flipd $(DESTDIR)/usr/sbin/flipd
clean:
	rm -f flipd
.PHONY: all install clean
