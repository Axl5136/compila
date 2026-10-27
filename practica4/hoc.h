#include "conjunto.h"

typedef struct Symbol { /* entrada de la tabla de simbolos */
    char *name;
    short type; /* VAR, BLTIN, INDEF, NUMBER */
    union {
        Conjunto *val;                  /* si es VAR o constante */
        Conjunto *(*ptr)(Conjunto *);   /* si es BLTIN */
    } u;
    struct Symbol *next;
} Symbol;

Symbol *install(char *s, int t, Conjunto *d);
Symbol *lookup(char *s);
void execerror(char *s, char *t);
void init(void);

/* pila del interprete: un dato es conjunto o simbolo */
typedef union Datum {
    Conjunto *val;
    Symbol *sym;
} Datum;

Datum pop(void);
void push(Datum d);
void popd(void); /* instruccion: descarta el tope (asgn) */

typedef void (*Inst)(void); /* instruccion de la maquina virtual */

#define STOP ((Inst)0)

extern Inst prog[];
Inst *code(Inst f);
void initcode(void);
void execute(Inst *p);

void eval(void);
void add(void);
void sub(void);
void mul(void);
void divide(void); /* HOC4: div, renombrada por conflicto con stdlib */
void negate(void);
void power(void);
void assign(void);
void bltin(void);
void varpush(void);
void constpush(void);
void print(void);
void equal(void);
void subset(void);
