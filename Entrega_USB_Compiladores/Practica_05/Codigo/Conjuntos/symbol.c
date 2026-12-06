#include <stdlib.h>
#include <string.h>
#include "hoc.h"

static Symbol *symlist = 0;

Symbol *lookup(char *s) {
    Symbol *sp;
    for (sp = symlist; sp != (Symbol *)0; sp = sp->next)
        if (strcmp(sp->name, s) == 0)
            return sp;
    return 0;
}

Symbol *install(char *s, int t, Conjunto *d) {
    Symbol *sp = (Symbol *)malloc(sizeof(Symbol));
    if (sp == 0)
        execerror("sin memoria", (char *)0);
    sp->name = (char *)malloc(strlen(s) + 1);
    if (sp->name == 0)
        execerror("sin memoria", (char *)0);
    strcpy(sp->name, s);
    sp->type = t;
    sp->u.val = d;
    sp->next = symlist;
    symlist = sp;
    return sp;
}
