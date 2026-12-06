CC ?= cc
CFLAGS ?= -O2
YACC_CMD ?= $(shell command -v byacc 2>/dev/null || echo 'bison -y')
PYTHON ?= python3

SRC = y.tab.c symbol.c code.c init.c

minisql: $(SRC) y.tab.h sql.h Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -Wall -Wextra -o $@ $(SRC) $(LDFLAGS) $(LDLIBS) -lm

y.tab.c: sql.y
	$(YACC_CMD) -d sql.y

y.tab.h: y.tab.c
	@test -f $@ || $(YACC_CMD) -d sql.y

demo: minisql
	./minisql pruebas/esquema.sql pruebas/datos.sql pruebas/crud.sql

test: minisql
	$(PYTHON) pruebas/verificar.py --binario ./minisql

.build/minisql-sanitizado: $(SRC) y.tab.h sql.h Makefile
	mkdir -p .build
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -Wall -Wextra -g -fno-omit-frame-pointer \
	    -fsanitize=address,undefined -o $@ $(SRC) $(LDFLAGS) $(LDLIBS) -lm

test-sanitize: .build/minisql-sanitizado
	UBSAN_OPTIONS=halt_on_error=1 $(PYTHON) pruebas/verificar.py --binario .build/minisql-sanitizado

clean:
	rm -f minisql y.tab.c y.tab.h y.output *.o .build/minisql-sanitizado
.PHONY: clean demo test test-sanitize
