/* code.c -- maquina de pila de hoc7 (hoc4 + if/while + for + funciones), con numeros grandes
 *
 * CAMBIOS para la Practica 7 (funciones y procedimientos), respecto a la Practica 6:
 *   + Frame, frame[], fp y returning: marco de llamada (como hoc6)
 *   + call(): llama a una funcion o procedimiento; arg()/argassign(): leen y
 *     asignan $n; funcret()/procret(): regresan de la llamada; define(): guarda
 *     el inicio del codigo de la funcion y mueve progbase
 *   + arg() y argassign() trabajan con Grande: arg() mete una COPIA del argumento;
 *     argassign() libera el Grande anterior del argumento y deja el nuevo
 *   + ret() saca los argumentos con drop() (en hoc6 era pop(), que aqui dejaria
 *     los Grande sin liberar)
 *   + whilecode(), ifcode() y forcode() revisan returning para terminar cuando
 *     hay un return dentro del cuerpo; execute() tambien se detiene con returning
 *   + initcode(): progp vuelve a progbase (no a prog, para no borrar las funciones
 *     ya definidas) y reinicia fp y returning
 *   + NSTACK sube de 256 a 1024 para que la recursion pueda ser mas profunda
 *
 * CAMBIOS para la Practica 6 (ciclo for), respecto a la Practica 5:
 *   + forcode(): instruccion de maquina del ciclo for. Trabaja con Grande
 *     porque la condicion termina en tobool, que siempre deja un dval en la
 *     pila (sea cual sea el tipo de los operandos). Las partes inicio e
 *     incremento terminan en drop, que libera el Grande que dejaron.
 *     Todo lo demas de este archivo queda igual que en la Practica 5.
 *
 * CAMBIOS para la Practica 5 (hoc5), respecto a la Practica 4:
 *   + gt(), lt(), eq(), ge(), le(), ne(): comparan dos Grande con g_cmp() y
 *     dejan el resultado (1.0 o 0.0) en la parte dval de un Datum. Ese Datum
 *     NO es un Grande, asi que se mete a la pila marcado con es_grande = 0.
 *   + and_(), or_(), not_(): operadores logicos; aceptan como operando un
 *     dval (resultado de una comparacion) o un Grande (0 = falso, otro = verdadero)
 *   + tobool(): instruccion que genera la gramatica al final de cada condicion
 *     para que lo que quede en la pila sea siempre un dval
 *   + ifcode() y whilecode(): leen la condicion en la parte dval del Datum
 *   + prexpr(): ejecuta "print expr" (imprime un Grande o un dval)
 *   + drop() sustituye a pop1() de hoc5: descarta el tope y libera el Grande
 *     si lo es (en hoc5 solo bajaba el apuntador de la pila)
 *   + popk()/popg()/popbool(): sacan el tope sabiendo de que tipo es (esval[]).
 *     La aritmetica usa popg(), de modo que  (3 > 2) + 1  tambien funciona.
 *
 * CAMBIOS respecto a hoc4 original:
 *   - Datum.val es un Grande * (antes double). Todo Grande que viaja por la
 *     pila pertenece a la pila: quien lo saca (pop) lo libera con g_libera.
 *   + se agrega un arreglo paralelo "esval[]" que marca que entradas de la pila
 *     son Grande (hay que liberar) y cuales son Symbol (no se liberan); asi,
 *     si hay un error a medias, initcode() libera lo que haya quedado.
 *   + drop(): como pop pero libera el Grande (se usa al terminar una asignacion)
 *   + div_() hace division entera y detecta division entre cero
 *   + power()/bltin() detectan el NULL que devuelven g_pot()/g_fact()
 *   + constpush() mete una COPIA de la constante (la tabla conserva la suya)
 *   + eval() mete una COPIA del valor de la variable
 *   + assign(): la variable se queda con el Grande y la pila recibe una copia
 */
#include <stdio.h>
#include <stdint.h>
#include "hoc.h"
#include "y.tab.h"

#define NSTACK  1024
static Datum stack[NSTACK];       /* la pila */
static char  esval[NSTACK];       /* esval[i] = 1 si stack[i] es un Grande (propio) */
static Datum *stackp;             /* siguiente lugar libre en la pila */
#define NPROG   2000
Inst  prog[NPROG];                /* RAM de la maquina */
Inst *progp;                      /* siguiente lugar libre para la generacion de codigo */
Inst *pc;                         /* contador de programa durante la ejecucion */
Inst *progbase = prog;            /* inicio del codigo de la linea actual (las funciones quedan antes) */
int   returning;                  /* 1 si se ejecuto un return y hay que salir de la funcion */

typedef struct Frame {            /* nivel de la pila de llamadas a proc/func */
    Symbol *sp;                   /* entrada en la tabla de simbolos */
    Inst   *retpc;                /* donde reanudar despues del retorno */
    Datum  *args;                 /* primer argumento; puede ser stackp si no hay argumentos */
    int     nargs;                /* numero de argumentos */
} Frame;
#define NFRAME  1000
static Frame  frame[NFRAME];
static Frame *fp;                 /* apuntador al nivel actual */

void initcode(void)
{
    if (stackp)                   /* liberar lo que haya quedado tras un error */
        while (stackp > stack) {
            stackp--;
            if (esval[stackp - stack])
                g_libera(stackp->val);
        }
    stackp = stack;
    progp  = progbase;            /* el codigo de las funciones definidas se conserva */
    fp     = frame;
    returning = 0;
}

static void push(Datum d, int es_grande)      /* meter d en la pila */
{
    if (stackp >= &stack[NSTACK]) {
        if (es_grande) g_libera(d.val);
        execerror("desbordamiento de pila", (char *)0);
    }
    esval[stackp - stack] = (char)es_grande;
    *stackp++ = d;
}

static Datum popk(int *es_grande)  /* sacar el tope y decir si es un Grande propio */
{
    if (stackp <= stack)
        execerror("pila vacia", (char *)0);
    --stackp;
    *es_grande = esval[stackp - stack];
    return *stackp;
}

Datum pop(void)                   /* sacar y retornar el elemento del tope */
{
    int es;
    return popk(&es);
}

static void pushd(double v)       /* meter un resultado logico (dval) en la pila */
{
    Datum d;
    d.dval = v;
    push(d, 0);                   /* no es un Grande: no hay nada que liberar */
}

static Grande *popg(void)         /* sacar el tope COMO Grande (propio de quien lo llama) */
{
    int es;
    Datum d = popk(&es);
    if (!es)                      /* era un dval: verdadero -> 1, falso -> 0 */
        d.val = g_desde_ulong(d.dval != 0.0);
    return d.val;
}

static int popbool(void)          /* sacar el tope como valor de verdad */
{
    int es, t;
    Datum d = popk(&es);
    if (es) {                     /* Grande: es verdadero si es distinto de cero */
        t = !g_es_cero(d.val);
        g_libera(d.val);
    } else
        t = d.dval != 0.0;
    return t;
}

void constpush(void)              /* meter una constante a la pila */
{
    Datum d;
    d.val = g_copia(((Symbol *)*pc++)->u.val);
    push(d, 1);
}

void varpush(void)                /* meter una variable (su simbolo) a la pila */
{
    Datum d;
    d.sym = (Symbol *)(*pc++);
    push(d, 0);
}

void eval(void)                   /* evaluar una variable en la pila */
{
    Datum d;
    d = pop();
    if (d.sym->type == INDEF)
        execerror("variable no definida", d.sym->name);
    if (d.sym->type != VAR)
        execerror("el simbolo ya no es una variable", d.sym->name);
    d.val = g_copia(d.sym->u.val);
    push(d, 1);
}

void add(void)                    /* sumar los dos elementos superiores de la pila */
{
    Datum d1;
    Grande *a, *b;
    b = popg();
    a = popg();
    d1.val = g_suma(a, b);
    g_libera(a);
    g_libera(b);
    push(d1, 1);
}

void sub(void)
{
    Datum d1;
    Grande *a, *b;
    b = popg();
    a = popg();
    d1.val = g_resta(a, b);
    g_libera(a);
    g_libera(b);
    push(d1, 1);
}

void mul(void)
{
    Datum d1;
    Grande *a, *b;
    b = popg();
    a = popg();
    d1.val = g_mult(a, b);
    g_libera(a);
    g_libera(b);
    push(d1, 1);
}

void div_(void)                   /* division entera (trunca hacia cero) */
{
    Datum d1;
    Grande *a, *b;
    b = popg();
    a = popg();
    if (g_es_cero(b)) {
        g_libera(a);
        g_libera(b);
        execerror("division entre cero", (char *)0);
    }
    d1.val = g_div(a, b);
    g_libera(a);
    g_libera(b);
    push(d1, 1);
}

void negate(void)
{
    Datum d;
    Grande *a = popg();
    d.val = g_negado(a);
    g_libera(a);
    push(d, 1);
}

void power(void)
{
    Datum d1;
    Grande *a, *b, *r;
    b = popg();
    a = popg();
    r = g_pot(a, b);              /* NULL si hay error (ya aviso) */
    g_libera(a);
    g_libera(b);
    if (!r)
        execabort();
    d1.val = r;
    push(d1, 1);
}

void assign(void)                 /* asignar el valor superior al simbolo siguiente */
{
    Datum d1, d2;
    d1 = pop();                   /* el simbolo (lo metio varpush) */
    d2.val = popg();              /* el valor como Grande propio (un dval se vuelve 0 o 1) */
    if (d1.sym->type != VAR && d1.sym->type != INDEF) {
        g_libera(d2.val);
        execerror("asignacion a algo que no es variable", d1.sym->name);
    }
    if (d1.sym->type == VAR)
        g_libera(d1.sym->u.val);  /* se descarta el valor anterior */
    d1.sym->u.val = d2.val;       /* la variable se queda con el Grande */
    d1.sym->type  = VAR;
    d2.val = g_copia(d2.val);     /* la pila recibe una copia (asgn tambien es expr) */
    push(d2, 1);
}

void drop(void)                   /* sacar el tope de la pila y descartarlo (pop1 de hoc5) */
{
    int es;
    Datum d = popk(&es);
    if (es)                       /* si es un Grande hay que liberarlo; un dval no */
        g_libera(d.val);
}

static void imprime_tope(void)    /* saca el tope y lo imprime: Grande o resultado logico */
{
    int es;
    Datum d = popk(&es);
    if (es) {
        g_imprime(d.val);
        g_libera(d.val);
    } else
        putchar(d.dval != 0.0 ? '1' : '0');
}

void print(void)                  /* expresion suelta: sacar el tope e imprimirlo */
{
    putchar('\t');
    imprime_tope();
    putchar('\n');
}

void printnl(void)                /* "print()": imprime una linea en blanco */
{
    putchar('\n');
}

void prexpr(void)                 /* "print expr": imprime el valor y salta de linea */
{
    imprime_tope();
    putchar('\n');
}

void bltin(void)                  /* evaluar un predefinido en el tope de la pila */
{
    Datum d;
    Symbol *sp = (Symbol *)*pc++;
    Grande *a = popg();
    Grande *r = sp->u.ptr(a);     /* NULL si hay error (ya aviso) */
    g_libera(a);
    if (!r)
        execabort();
    d.val = r;
    push(d, 1);
}

Inst *code(Inst f)                /* instalar una instruccion u operando */
{
    Inst *oprogp = progp;
    if (progp >= &prog[NPROG])
        execerror("programa demasiado grande", (char *)0);
    *progp++ = f;
    return oprogp;
}

void execute(Inst *p)             /* ejecucion con la maquina */
{
    for (pc = p; *pc != STOP && !returning; )
        (*pc++)();
}

/* ================= Practica 5: comparaciones =================
 * Cada una saca dos Grande (d2 es el de arriba), los compara con g_cmp(),
 * los libera y mete en la pila un Datum cuya parte dval vale 1.0 o 0.0.
 */
void gt(void)                     /* a > b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c > 0));
}

void lt(void)                     /* a < b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c < 0));
}

void ge(void)                     /* a >= b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c >= 0));
}

void le(void)                     /* a <= b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c <= 0));
}

void eq(void)                     /* a == b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c == 0));
}

void ne(void)                     /* a != b */
{
    Grande *a, *b;
    b = popg();
    a = popg();
    int c = g_cmp(a, b);
    g_libera(a);
    g_libera(b);
    pushd((double)(c != 0));
}

/* ================= Practica 5: operadores logicos =================
 * (como en hoc5, evaluan siempre los dos operandos: no hay corto circuito)
 */
void and_(void)
{
    int b = popbool();
    int a = popbool();
    pushd((double)(a && b));
}

void or_(void)
{
    int b = popbool();
    int a = popbool();
    pushd((double)(a || b));
}

void not_(void)
{
    int a = popbool();
    pushd((double)(!a));
}

void tobool(void)                 /* deja en el tope un dval: 1.0 si era verdadero, 0.0 si no */
{
    int a = popbool();
    pushd((double)a);
}

/* ================= Practica 5: control de flujo =================
 * La gramatica genera, para cada if/while, un bloque de la forma:
 *
 *   whilecode:  whilecode | cuerpo | siguiente | cond... STOP | cuerpo... STOP
 *   ifcode:     ifcode | then | else | siguiente | cond... STOP | then... STOP | else... STOP
 *
 * Al ejecutarse whilecode()/ifcode(), pc ya apunta al primer campo (savepc).
 * La condicion (que termina en tobool) deja un Datum con dval = 1.0 o 0.0.
 */
void whilecode(void)
{
    Datum d;
    Inst *savepc = pc;            /* savepc[0] = cuerpo, savepc[1] = siguiente proposicion */

    execute(savepc + 2);          /* condicion */
    d = pop();
    while (d.dval) {
        execute(*((Inst **)(savepc)));    /* cuerpo */
        if (returning) break;             /* hubo un return dentro del cuerpo */
        execute(savepc + 2);              /* condicion otra vez */
        d = pop();
    }
    if (!returning)
        pc = *((Inst **)(savepc + 1));    /* siguiente proposicion */
}

void ifcode(void)
{
    Datum d;
    Inst *savepc = pc;            /* savepc[0] = parte then, [1] = parte else, [2] = siguiente */

    execute(savepc + 3);          /* condicion */
    d = pop();
    if (d.dval)
        execute(*((Inst **)(savepc)));
    else if (*((Inst **)(savepc + 1)))    /* hay parte else? */
        execute(*((Inst **)(savepc + 1)));
    if (!returning)
        pc = *((Inst **)(savepc + 2));    /* siguiente proposicion */
}

/* ================= Practica 6: ciclo for =================
 * for (inicio; condicion; incremento) cuerpo
 *
 * La gramatica genera, en postfijo, el siguiente MAPA DE MEMORIA:
 *
 *   forcode | inicio | condicion | incremento | cuerpo | siguiente |   <- 5 casillas
 *   inicio ...      drop   STOP
 *   condicion ...   tobool STOP
 *   incremento ...  drop   STOP
 *   cuerpo ...             STOP
 *   siguiente proposicion ...
 *
 * Al ejecutarse forcode(), pc ya apunta a la casilla "inicio" (savepc).
 * Cada casilla guarda la direccion donde empieza su trozo de codigo, o 0 si
 * esa parte se omitio en el programa fuente (for (;;) es un ciclo infinito,
 * como en C). execute() cambia pc, por eso se trabaja con savepc.
 */
void forcode(void)
{
    Datum d;
    Inst *savepc = pc;            /* savepc[0] = inicio, [1] = condicion, [2] = incremento,
                                     [3] = cuerpo,       [4] = siguiente proposicion */
    Inst *inicio = *((Inst **)(savepc));
    Inst *cond   = *((Inst **)(savepc + 1));
    Inst *incr   = *((Inst **)(savepc + 2));
    Inst *cuerpo = *((Inst **)(savepc + 3));

    if (inicio)
        execute(inicio);          /* se ejecuta una sola vez, antes del ciclo */
    for (;;) {
        if (cond) {               /* sin condicion = siempre verdadera */
            execute(cond);
            d = pop();            /* tobool dejo un dval (no hay nada que liberar) */
            if (!d.dval)
                break;
        }
        execute(cuerpo);
        if (returning) break;     /* hubo un return dentro del cuerpo */
        if (incr)
            execute(incr);        /* despues de cada iteracion, antes de la condicion */
    }
    if (!returning)
        pc = *((Inst **)(savepc + 4));    /* siguiente proposicion */
}

/* ================= Practica 7: funciones y procedimientos =================
 * Como en hoc6: los argumentos reales se evaluan y quedan en la pila (el ultimo
 * arriba); call() guarda un Frame y ejecuta el codigo de la funcion; $n se lee
 * con arg() y se asigna con argassign(); funcret()/procret() sacan los argumentos
 * de la pila y reanudan despues de la llamada.
 *
 * Con Grande hay que cuidar la memoria: cada argumento en la pila es un Grande
 * PROPIO de la pila (o un dval, que no se libera; lo dice esval[]).
 *   - arg() mete una COPIA del argumento (el original sigue en la pila).
 *   - argassign() libera el Grande anterior del argumento y se queda con el nuevo.
 *   - ret() libera los argumentos con drop().
 */
void define(Symbol *sp)           /* poner en la tabla el codigo de una funcion o procedimiento */
{
    sp->u.defn = progbase;        /* inicio del codigo (el cuerpo) */
    progbase   = progp;           /* el siguiente codigo empieza aqui */
}

void call(void)                   /* llamar a una funcion o procedimiento */
{
    Symbol *sp = (Symbol *)pc[0]; /* entrada de la tabla de simbolos de la funcion */

    if (sp->type != (int)(intptr_t)pc[2])
        execerror("la rutina cambio de tipo", sp->name);
    if (fp++ >= &frame[NFRAME - 1])
        execerror(sp->name, "llamada anidada demasiado profunda");
    fp->sp    = sp;
    fp->nargs = (int)(intptr_t)pc[1];
    fp->retpc = pc + 3;           /* simbolo, cantidad y tipo esperado */
    fp->args  = stackp - fp->nargs; /* valido tambien en una llamada sin argumentos */
    execute(sp->u.defn);
    returning = 0;
}

static void ret(void)             /* terminar la llamada: sacar los argumentos y regresar */
{
    int i;
    for (i = 0; i < fp->nargs; i++)
        drop();                   /* libera cada argumento (un Grande propio de la pila) */
    pc = fp->retpc;
    --fp;
    returning = 1;
}

void funcret(void)                /* regresar de una funcion con un valor */
{
    int es;
    Datum d;
    if (fp->sp->type == PROCEDURE)
        execerror(fp->sp->name, "(proc) regresa un valor");
    d = popk(&es);                /* conservar el valor de retorno (Grande o dval) */
    ret();
    push(d, es);
}

void procret(void)                /* regresar de un procedimiento */
{
    if (fp->sp->type == FUNCTION)
        execerror(fp->sp->name, "(func) no regresa ningun valor");
    ret();
}

static Datum *getarg(void)        /* apuntador al argumento $n dentro de la pila */
{
    int narg = (int)(intptr_t)*pc++;
    if (narg > fp->nargs)
        execerror(fp->sp->name, "no tiene suficientes argumentos");
    return &fp->args[narg - 1];
}

void arg(void)                    /* meter el argumento $n en la pila (una COPIA) */
{
    Datum *p = getarg();
    Datum d;
    if (esval[p - stack]) {       /* Grande: la pila recibe otra copia */
        d.val = g_copia(p->val);
        push(d, 1);
    } else                        /* dval (resultado de una comparacion): no hay que liberar */
        pushd(p->dval);
}

void argassign(void)              /* asignar el valor del tope a $n (deja el valor en la pila) */
{
    Datum *p = getarg();
    Datum d;
    int i = (int)(p - stack);
    Grande *g = popg();           /* el valor como Grande propio (un dval se vuelve 0 o 1) */
    if (esval[i])
        g_libera(p->val);         /* se descarta el valor anterior del argumento */
    p->val  = g;                  /* el argumento se queda con el Grande */
    esval[i] = 1;
    d.val = g_copia(g);           /* la pila recibe una copia (asgn tambien es expr) */
    push(d, 1);
}
