#include "conjunto.h"

typedef struct Symbol {
    char *name;
    short type; /* VAR, BLTIN, INDEF, NUMBER o palabra reservada */
    union {
        Conjunto *val;
        Conjunto *(*ptr)(Conjunto *);
    } u;
    struct Symbol *next;
} Symbol;

Symbol *install(char *s, int t, Conjunto *d);
Symbol *lookup(char *s);
void execerror(char *s, char *t);
void init(void);

/* Un dato puede ser conjunto, booleano o simbolo. */
typedef union Datum {
    Conjunto *val;
    double dval;
    Symbol *sym;
} Datum;

Datum pop(void);
void push(Datum d);
void popd(void);

typedef void (*Inst)(void);

#define STOP ((Inst)0)

extern Inst prog[];
extern Inst *progp;
Inst *code(Inst f);
void initcode(void);
void execute(Inst *p);

void eval(void);
void add(void);
void sub(void);
void mul(void);
void negate(void);
void power(void);
void assign(void);
void bltin(void);
void varpush(void);
void constpush(void);
void print(void);
void printbool(void);

void gt(void);
void lt(void);
void eq(void);
void ge(void);
void le(void);
void ne(void);
void and(void);
void or(void);
void not(void);
void ifcode(void);
void whilecode(void);
