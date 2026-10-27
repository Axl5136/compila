#include "hoc.h"
#include "y.tab.h"

#define NSTACK 256
static Datum stack[NSTACK]; /* pila de datos */
static Datum *stackp;       /* siguiente lugar libre */

#define NPROG 2000
Inst prog[NPROG]; /* memoria de instrucciones */
Inst *progp;      /* siguiente instruccion a generar */
Inst *pc;         /* contador de programa al ejecutar */

void initcode(void) {
    stackp = stack;
    progp = prog;
}

void push(Datum d) {
    if (stackp >= &stack[NSTACK])
        execerror("desbordamiento de pila", (char *)0);
    *stackp++ = d;
}

Datum pop(void) {
    if (stackp <= stack)
        execerror("pila vacia", (char *)0);
    return *--stackp;
}

void popd(void) {
    (void)pop();
}

/* saca el conjunto constante del Symbol que sigue en el programa */
void constpush(void) {
    Datum d;
    d.val = ((Symbol *)*pc++)->u.val;
    push(d);
}

/* saca el apuntador a variable que sigue en el programa */
void varpush(void) {
    Datum d;
    d.sym = (Symbol *)(*pc++);
    push(d);
}

void eval(void) {
    Datum d;
    d = pop();
    if (d.sym->type == INDEF)
        execerror("variable no definida", d.sym->name);
    d.val = d.sym->u.val;
    push(d);
}

void add(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.val = unirConjunto(d1.val, d2.val);
    push(d1);
}

void sub(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.val = diferenConjunto(d1.val, d2.val);
    push(d1);
}

void mul(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.val = intersecConjunto(d1.val, d2.val);
    push(d1);
}

void divide(void) {
    pop();
    pop();
    execerror("no hay division de conjuntos", (char *)0);
}

void negate(void) {
    Datum d;
    d = pop();
    d.val = complementoConjunto(d.val);
    push(d);
}

void power(void) {
    Datum d;
    d = pop();
    imprimePotencia(d.val);
    push(d);
}

void assign(void) {
    Datum d1, d2;
    d1 = pop();
    d2 = pop();
    if (d1.sym->type != VAR && d1.sym->type != INDEF)
        execerror("asignacion a no-variable", d1.sym->name);
    d1.sym->u.val = d2.val;
    d1.sym->type = VAR;
    push(d2);
}

void print(void) {
    Datum d;
    d = pop();
    printf("= ");
    imprimeConjunto(d.val);
}

void bltin(void) {
    Datum d;
    Conjunto *(*fp)(Conjunto *);
    d = pop();
    fp = (Conjunto *(*)(Conjunto *))(*pc++);
    d.val = (*fp)(d.val);
    push(d);
}

void equal(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    if (iguales(d1.val, d2.val))
        printf("= si\n");
    else
        printf("= no\n");
}

void subset(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    if (subconjunto(d1.val, d2.val))
        printf("= si\n");
    else
        printf("= no\n");
}

Inst *code(Inst f) {
    Inst *oprogp = progp;
    if (progp >= &prog[NPROG])
        execerror("programa demasiado grande", (char *)0);
    *progp++ = f;
    return oprogp;
}

void execute(Inst *p) {
    for (pc = p; *pc != STOP; )
        (*pc++)();
}
