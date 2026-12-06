# byacc funciona con las Command Line Tools de macOS, sin Xcode completo.
YACC_CMD ?= $(shell command -v byacc 2>/dev/null || echo "bison -y")
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra
PYTHON ?= python3
SOURCES = y.tab.c code.c symbol.c init.c math.c

calc: $(SOURCES) y.tab.h hoc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SOURCES) $(LDFLAGS) $(LDLIBS)

y.tab.c: hoc7.y hoc.h
	$(YACC_CMD) -d hoc7.y

# Evita dos ejecuciones simultaneas de yacc con make -j.
y.tab.h: y.tab.c
	@test -f $@ || $(YACC_CMD) -d hoc7.y

test: calc
	$(PYTHON) verificar.py --binary ./calc

calc_san: $(SOURCES) y.tab.h hoc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -g -fno-omit-frame-pointer -fsanitize=address,undefined -o $@ $(SOURCES) $(LDFLAGS) $(LDLIBS)

test-sanitize: calc_san
	UBSAN_OPTIONS=halt_on_error=1 $(PYTHON) verificar.py --binary ./calc_san

clean:
	rm -f calc calc_san y.tab.c y.tab.h *.o
	rm -rf calc_san.dSYM __pycache__
.PHONY: test test-sanitize clean

