# Makefile for Nova (from scratch, C)
#
# Targets:
#   make           Build ./nova and ./niv
#   make install   Install to /usr/local/bin (sudo if needed)
#   make uninstall Remove from /usr/local/bin
#   make test      Run example programs
#   make clean     Remove build artifacts
#   make run       Build and launch REPL

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -Wno-unused-parameter -Wno-clobbered -Wno-format-truncation -std=c11 -g -D_POSIX_C_SOURCE=200809L -Iinclude
LDFLAGS ?=
LIBS    ?= -lm

PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin

SRC = src/core.c src/value.c src/chunk.c src/lexer.c src/compiler.c \
      src/vm.c src/gc.c src/builtin.c src/niv.c src/diag.c src/main.c
OBJ = $(SRC:.c=.o)
HDR = include/nova.h include/value.h include/chunk.h include/lexer.h \
      include/compiler.h include/vm.h include/gc.h include/builtin.h include/niv.h

.PHONY: all clean install uninstall test run

all: nova niv

nova: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDFLAGS) $(LIBS)

niv: nova
	@ln -sf nova niv  # niv is nova with argv[0]=="niv" (main.c dispatches)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c -o $@ $<

install: nova niv
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 nova $(DESTDIR)$(BINDIR)/nova
	ln -sf nova $(DESTDIR)$(BINDIR)/niv
	@echo ""
	@echo "  🪐 Nova installed. Try: nova --version"

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/nova $(DESTDIR)$(BINDIR)/niv

test: nova
	@echo "=== Running examples ==="
	@for f in examples/*.nv; do \
		printf "  %-30s " "$$f"; \
		./nova $$f > /tmp/nova_out.txt && echo "✅" || { echo "❌"; cat /tmp/nova_out.txt; exit 1; }; \
	done
	@echo ""
	@echo "All examples passed."

run: nova
	./nova

clean:
	rm -f $(OBJ) nova niv
