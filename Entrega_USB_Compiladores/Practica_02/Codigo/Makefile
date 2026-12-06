BYACCJ ?= byaccj
JAVAC ?= javac
JAVA ?= java

all: compile

compile:
	$(JAVAC) *.java

run: compile
	$(JAVA) Parser

parser:
	$(BYACCJ) -J forma.y

clean:
	rm -f *.class y.output

.PHONY: all compile run parser clean
