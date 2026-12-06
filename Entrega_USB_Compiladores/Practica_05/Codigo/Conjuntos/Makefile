Gram = y.tab.c y.tab.h

all: $(Gram)
	gcc -Wall -Wextra -o conj y.tab.c conjunto.c symbol.c init.c code.c
	@echo Compiled

$(Gram): conjunto.y hoc.h conjunto.h
	bison -y -d conjunto.y

clean:
	rm -f y.tab.c y.tab.h conj y.output
	@echo Clean
