#include "hoc.h"
#include "y.tab.h"

static struct {
    char *name;
    int token;
} keywords[] = {
    { "if", IF },
    { "else", ELSE },
    { "while", WHILE },
    { "print", PRINT },
    { "al", AL },
    { 0, 0 }
};

static struct {
    char *name;
    Conjunto *(*func)(Conjunto *);
} builtins[] = {
    { "potencia", potenciaConjunto },
    { "incrementa", incrementaConjunto },
    { 0, 0 }
};

void init(void) {
    int i;
    Symbol *s;

    for (i = 0; keywords[i].name; i++)
        install(keywords[i].name, keywords[i].token, 0);

    for (i = 0; builtins[i].name; i++) {
        s = install(builtins[i].name, BLTIN, 0);
        s->u.ptr = builtins[i].func;
    }
}
