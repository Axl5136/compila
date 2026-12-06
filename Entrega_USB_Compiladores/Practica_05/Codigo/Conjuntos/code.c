#include "hoc.h"
#include "y.tab.h"

#define NSTACK 256
static Datum stack[NSTACK];
static Datum *stackp;

#define NPROG 2000
Inst prog[NPROG];
Inst *progp;
Inst *pc;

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

void constpush(void) {
    Datum d;
    d.val = ((Symbol *)*pc++)->u.val;
    push(d);
}

void varpush(void) {
    Datum d;
    d.sym = (Symbol *)*pc++;
    push(d);
}

void eval(void) {
    Datum d = pop();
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

void negate(void) {
    Datum d = pop();
    d.val = complementoConjunto(d.val);
    push(d);
}

void power(void) {
    Datum d = pop();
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
    Datum d = pop();
    printf("= ");
    imprimeConjunto(d.val);
}

void printbool(void) {
    Datum d = pop();
    printf("= %s\n", d.dval ? "si" : "no");
}

void bltin(void) {
    Datum d = pop();
    Conjunto *(*fp)(Conjunto *);
    fp = (Conjunto *(*)(Conjunto *))*pc++;
    d.val = (*fp)(d.val);
    push(d);
}

void whilecode(void) {
    Datum d;
    Inst *savepc = pc;

    execute(savepc + 2);
    d = pop();
    while (d.dval) {
        execute(*(Inst **)savepc);
        execute(savepc + 2);
        d = pop();
    }
    pc = *(Inst **)(savepc + 1);
}

void ifcode(void) {
    Datum d;
    Inst *savepc = pc;

    execute(savepc + 3);
    d = pop();
    if (d.dval)
        execute(*(Inst **)savepc);
    else if (*(Inst **)(savepc + 1))
        execute(*(Inst **)(savepc + 1));
    pc = *(Inst **)(savepc + 2);
}

void gt(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = subconjunto(d2.val, d1.val) && !iguales(d1.val, d2.val);
    push(d1);
}

void lt(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = subconjunto(d1.val, d2.val) && !iguales(d1.val, d2.val);
    push(d1);
}

void ge(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = subconjunto(d2.val, d1.val);
    push(d1);
}

void le(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = subconjunto(d1.val, d2.val);
    push(d1);
}

void eq(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = iguales(d1.val, d2.val);
    push(d1);
}

void ne(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = !iguales(d1.val, d2.val);
    push(d1);
}

void and(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = d1.dval != 0.0 && d2.dval != 0.0;
    push(d1);
}

void or(void) {
    Datum d1, d2;
    d2 = pop();
    d1 = pop();
    d1.dval = d1.dval != 0.0 || d2.dval != 0.0;
    push(d1);
}

void not(void) {
    Datum d = pop();
    d.dval = d.dval == 0.0;
    push(d);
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
