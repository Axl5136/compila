/* code.c  --  Maquina de pila de MiniSQL  (equivalente a code.c de hoc)
 *
 *   - code()      : genera codigo (lo llama la gramatica)
 *   - execute()   : ejecuta el codigo generado
 *   - push/pop    : la pila de datos
 *   - instrucciones: operadores (add, gt, and...) y sentencias SQL
 *
 * Idea clave: WHERE se compila a codigo, y SELECT/UPDATE/DELETE lo
 * ejecutan UNA VEZ POR FILA, igual que whilecode() ejecuta la condicion
 * de un while en cada vuelta.                                         */
#include "sql.h"
#include "y.tab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#define NSTACK 256
#define NPROG  4000
#define TEXTO_NUM 40
#define S(n)   ((n) == 1 ? "" : "s")           /* plural en mensajes */
#define MSG    if (!silencio) printf           /* mensajes de estado (se apagan en LOAD) */

static Datum  stack[NSTACK];                   /* la pila             */
static Datum *stackp;                          /* siguiente lugar libre */
Inst   prog[NPROG];                            /* la "maquina": codigo generado */
Inst  *progp;                                  /* siguiente lugar libre para generar */
Inst  *pc;                                     /* contador de programa */
int    trace = 0;                              /* 1 = mostrar traza    */
static int nivel = 0;                          /* anidamiento (para la traza) */

/* Contexto de la fila que se esta evaluando (lo usa colpush) */
static Tabla *cur_tabla = 0;
static Fila  *cur_fila  = 0;
static int    simulando = 0;                   /* 1 = UPDATE en pasada de prueba */

/* ================================================================== */
/*  Pila, generacion de codigo y ejecucion                             */
/* ================================================================== */

void initcode(void)                            /* preparar para una sentencia */
{
    progp = prog;
    stackp = stack;
    cur_tabla = 0;
    cur_fila = 0;
    simulando = 0;
    nivel = 0;
}

static void push(Datum d)
{
    if (stackp >= &stack[NSTACK])
        execerror("pila llena", (char *)0);
    *stackp++ = d;
}

static Datum pop(void)
{
    if (stackp == stack)
        execerror("pila vacia", (char *)0);
    return *--stackp;
}

Inst *code(Inst f)                             /* instalar una instruccion u operando */
{
    Inst *oprogp = progp;
    if (progp >= &prog[NPROG])
        execerror("programa demasiado grande", (char *)0);
    *progp++ = f;
    return oprogp;
}

static void traza(Inst *p);

void execute(Inst *p)                          /* ejecutar hasta STOP */
{
    nivel++;
    for (pc = p; *pc != STOP; ) {
        Inst f = *pc;
        if (trace)
            traza(pc);
        pc++;                                  /* pc ya apunta a los operandos */
        (*f)();
    }
    nivel--;
}

/* ================================================================== */
/*  Utilidades de valores                                              */
/* ================================================================== */

static Datum numero(double x)
{
    if (!isfinite(x))
        execerror("resultado numerico fuera de rango", NULL);
    Datum d; d.tipo = V_NUM; d.num = x; d.str = 0; return d;
}
static Datum nulo(void)
{
    Datum d; d.tipo = V_NULL; d.num = 0; d.str = 0; return d;
}

static Datum copiar(Datum d)                   /* las celdas son duenas de sus cadenas */
{
    if (d.tipo == V_STR)
        d.str = strcpy((char *)emalloc(strlen(d.str) + 1), d.str);
    return d;
}
static void liberar(Datum d)
{
    if (d.tipo == V_STR)
        free(d.str);
}

static const char *texto(Datum d, char *buf)   /* valor -> texto imprimible */
{
    if (d.tipo == V_NULL) return "NULL";
    if (d.tipo == V_STR)  return d.str;
    snprintf(buf, TEXTO_NUM, "%.10g", d.num);
    return buf;
}

static int verdad(Datum d)                     /* valor -> condicion */
{
    if (d.tipo == V_STR)
        execerror("la condicion debe ser numerica o logica", (char *)0);
    return d.tipo == V_NUM && d.num != 0.0;
}

static int indice_col(Tabla *t, char *nombre)  /* -1 si no existe */
{
    int i;
    for (i = 0; i < t->ncols; i++)
        if (strcmp(t->cols[i].nombre, nombre) == 0)
            return i;
    return -1;
}

static Tabla *obtener_tabla(Symbol *s)
{
    if (s->type != TABNAME)
        execerror("la tabla no existe", s->name);
    return s->u.tabla;
}

static void validar(Columna *c, Datum d)       /* chequeo de tipos de columna */
{
    if (d.tipo == V_NULL)
        return;
    if (c->tipo == C_TEXT) {
        if (d.tipo != V_STR)
            execerror("la columna espera TEXT", c->nombre);
    } else {
        if (d.tipo != V_NUM)
            execerror("la columna espera un numero", c->nombre);
        if (c->tipo == C_INT && d.num != floor(d.num))
            execerror("la columna INT espera un entero", c->nombre);
    }
}

static void liberar_fila(Tabla *t, Fila *f)
{
    int i;
    for (i = 0; i < t->ncols; i++)
        liberar(f->celdas[i]);
    free(f->celdas);
    free(f);
}

void liberar_tabla(Tabla *t)
{
    Fila *f = t->filas;
    while (f) {
        Fila *siguiente = f->sig;
        liberar_fila(t, f);
        f = siguiente;
    }
    free(t);
}

static Tabla *copiar_tabla(Tabla *t)
{
    Tabla *copia;
    Fila *f;
    int i;
    if (!almacen_activo())
        return NULL;
    copia = emalloc(sizeof(*copia));
    *copia = *t;
    copia->filas = copia->ultima = NULL;
    for (f = t->filas; f; f = f->sig) {
        Fila *nuevo = emalloc(sizeof(*nuevo));
        nuevo->celdas = emalloc(t->ncols * sizeof(Datum));
        for (i = 0; i < t->ncols; i++)
            nuevo->celdas[i] = copiar(f->celdas[i]);
        nuevo->seq = f->seq;
        if (copia->ultima) copia->ultima->sig = nuevo;
        else copia->filas = nuevo;
        copia->ultima = nuevo;
    }
    return copia;
}

static void confirmar_cambios(Symbol *s, Tabla *anterior)
{
    if (!guardar_tabla(s->u.tabla)) {
        liberar_tabla(s->u.tabla);
        s->u.tabla = anterior;
        execerror("no puedo guardar la tabla; se conservaron los datos anteriores", s->name);
    }
    if (anterior)
        liberar_tabla(anterior);
}

/* Evalua la condicion (codigo) para una fila: devuelve 1 si cumple.
 * cond == 0 significa "sin WHERE": todas las filas cumplen.           */
static int fila_cumple(Inst *cond, Tabla *t, Fila *f)
{
    if (cond == 0)
        return 1;
    cur_tabla = t;
    cur_fila = f;
    execute(cond);                             /* deja 0 o 1 en la pila */
    return verdad(pop());
}

static int marcar_filas(Inst *cond, Tabla *t)
{
    Fila *f;
    int total = 0;
    for (f = t->filas; f; f = f->sig) {
        f->marca = fila_cumple(cond, t, f);
        total += f->marca;
    }
    cur_tabla = NULL;
    cur_fila = NULL;
    return total;
}

static void verificar_columnas(Inst *p, Tabla *t);

/* ================================================================== */
/*  Instrucciones de pila / operandos                                  */
/* ================================================================== */

void constpush(void)                           /* mete numero o texto constante */
{
    Symbol *s = (Symbol *)*pc++;
    Datum d;
    if (s->type == NUMBER) {
        d = numero(s->u.num);
    } else {
        d.tipo = V_STR; d.num = 0; d.str = s->u.str;
    }
    push(d);
}

void nullpush(void)
{
    push(nulo());
}

void namepush(void)                            /* mete un NOMBRE (de tabla/columna) como texto */
{
    Symbol *s = (Symbol *)*pc++;
    Datum d;
    d.tipo = V_STR; d.num = 0; d.str = s->name;
    push(d);
}

void typepush(void)                            /* mete un tipo de columna */
{
    push(numero((double)LEEI(*pc++)));
}

void colpush(void)                             /* mete el valor de una columna de la fila actual */
{
    Symbol *s = (Symbol *)*pc++;
    int i;
    if (cur_tabla == 0 || cur_fila == 0)
        execerror("aqui no se pueden usar columnas", s->name);
    i = indice_col(cur_tabla, s->name);
    if (i < 0)
        execerror("columna desconocida", s->name);
    push(cur_fila->celdas[i]);
}

/* ================================================================== */
/*  Operadores (sacan operandos de la pila y meten el resultado)       */
/* ================================================================== */

static void aritmetica(char op)
{
    Datum b = pop(), a = pop();
    if (a.tipo == V_NULL || b.tipo == V_NULL) {    /* NULL contagia */
        push(nulo());
        return;
    }
    if (a.tipo != V_NUM || b.tipo != V_NUM)
        execerror("la aritmetica solo opera con numeros", (char *)0);
    switch (op) {
    case '+': push(numero(a.num + b.num)); break;
    case '-': push(numero(a.num - b.num)); break;
    case '*': push(numero(a.num * b.num)); break;
    case '/':
        if (b.num == 0.0)
            execerror("division entre cero", (char *)0);
        push(numero(a.num / b.num));
        break;
    }
}
void add(void)  { aritmetica('+'); }
void sub(void)  { aritmetica('-'); }
void mul(void)  { aritmetica('*'); }
void div_(void) { aritmetica('/'); }

void negate(void)
{
    Datum a = pop();
    if (a.tipo == V_NULL) { push(nulo()); return; }
    if (a.tipo != V_NUM)
        execerror("el menos unario solo opera con numeros", (char *)0);
    push(numero(-a.num));
}

enum { OP_GT, OP_GE, OP_LT, OP_LE, OP_EQ, OP_NE };

static void comparar(int op)
{
    Datum b = pop(), a = pop();
    int c, r = 0;
    if (a.tipo == V_NULL || b.tipo == V_NULL) {    /* con NULL nada se cumple */
        push(numero(0));
        return;
    }
    if (a.tipo != b.tipo)
        execerror("no se puede comparar un numero con un texto", (char *)0);
    if (a.tipo == V_NUM)
        c = (a.num > b.num) - (a.num < b.num);
    else
        c = strcmp(a.str, b.str);
    switch (op) {
    case OP_GT: r = c >  0; break;
    case OP_GE: r = c >= 0; break;
    case OP_LT: r = c <  0; break;
    case OP_LE: r = c <= 0; break;
    case OP_EQ: r = c == 0; break;
    case OP_NE: r = c != 0; break;
    }
    push(numero((double)r));
}
void gt(void) { comparar(OP_GT); }
void ge(void) { comparar(OP_GE); }
void lt(void) { comparar(OP_LT); }
void le(void) { comparar(OP_LE); }
void eq(void) { comparar(OP_EQ); }
void ne(void) { comparar(OP_NE); }

void and(void)
{
    Datum b = pop(), a = pop();
    push(numero((double)(verdad(a) && verdad(b))));
}
void or(void)
{
    Datum b = pop(), a = pop();
    push(numero((double)(verdad(a) || verdad(b))));
}
void not(void)
{
    Datum a = pop();
    push(numero((double)(!verdad(a))));
}
void isnull(void)
{
    Datum a = pop();
    push(numero((double)(a.tipo == V_NULL)));
}
void isnotnull(void)
{
    Datum a = pop();
    push(numero((double)(a.tipo != V_NULL)));
}

/* ================================================================== */
/*  Sentencias SQL                                                     */
/* ================================================================== */

/* CREATE TABLE: en la pila estan (nombre, tipo) de cada columna.
 * Operandos: [0]=simbolo de la tabla  [1]=numero de columnas          */
void createcode(void)
{
    Symbol *s = (Symbol *)pc[0];
    int n = LEEI(pc[1]);
    Columna cols[MAXCOLS];
    Tabla *t;
    int i, j;
    pc += 2;

    if (s->type == TABNAME)
        execerror("la tabla ya existe", s->name);
    if (n > MAXCOLS)
        execerror("demasiadas columnas", s->name);
    for (i = n - 1; i >= 0; i--) {             /* la ultima columna esta arriba */
        Datum tp = pop();
        Datum nm = pop();
        cols[i].tipo = (int)tp.num;
        cols[i].nombre = nm.str;
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < i; j++)
            if (strcmp(cols[i].nombre, cols[j].nombre) == 0)
                execerror("columna repetida", cols[i].nombre);

    t = (Tabla *)emalloc(sizeof(Tabla));
    t->nombre = s->name;
    t->ncols = n;
    for (i = 0; i < n; i++)
        t->cols[i] = cols[i];
    if (!guardar_tabla(t)) {
        liberar_tabla(t);
        execerror("no puedo crear el archivo de la tabla", s->name);
    }
    s->type = TABNAME;                         /* ahora el simbolo ES una tabla */
    s->u.tabla = t;
    MSG("Tabla '%s' creada.\n", s->name);
}

/* DROP TABLE.  Operandos: [0]=simbolo de la tabla */
void dropcode(void)
{
    Symbol *s = (Symbol *)*pc++;
    obtener_tabla(s);
    if (!borrar_archivo_tabla(s->name))
        execerror("no puedo eliminar el archivo de la tabla", s->name);
    liberar_tabla(obtener_tabla(s));
    s->type = UNDEF;
    s->u.tabla = 0;
    MSG("Tabla '%s' eliminada.\n", s->name);
}

/* INSERT.  En la pila: [nombres de columnas][valores].
 * Operandos: [0]=tabla  [1]=cuantos nombres (0 = todas)  [2]=cuantos valores */
void insertcode(void)
{
    Symbol *s = (Symbol *)pc[0];
    int nnom = LEEI(pc[1]), nval = LEEI(pc[2]);
    Tabla *t;
    Datum vals[MAXCOLS];
    char *nom[MAXCOLS];
    int idx[MAXCOLS], i, j;
    Fila *f, *ultima;
    pc += 3;

    t = obtener_tabla(s);
    if (nval > MAXCOLS || nnom > MAXCOLS)
        execerror("demasiados valores", t->nombre);
    for (i = nval - 1; i >= 0; i--)
        vals[i] = pop();
    for (i = nnom - 1; i >= 0; i--)
        nom[i] = pop().str;

    if (nnom == 0) {                           /* INSERT ... VALUES (...) */
        if (nval != t->ncols)
            execerror("numero de valores incorrecto para la tabla", t->nombre);
        for (i = 0; i < nval; i++)
            idx[i] = i;
    } else {                                   /* INSERT ... (cols) VALUES (...) */
        if (nnom != nval)
            execerror("distinto numero de columnas y de valores", (char *)0);
        for (i = 0; i < nnom; i++) {
            idx[i] = indice_col(t, nom[i]);
            if (idx[i] < 0)
                execerror("columna desconocida", nom[i]);
            for (j = 0; j < i; j++)
                if (idx[j] == idx[i])
                    execerror("columna repetida", nom[i]);
        }
    }
    for (i = 0; i < nval; i++)                 /* validar ANTES de modificar */
        validar(&t->cols[idx[i]], vals[i]);

    f = (Fila *)emalloc(sizeof(Fila));
    f->celdas = (Datum *)emalloc(t->ncols * sizeof(Datum));   /* todo NULL */
    for (i = 0; i < nval; i++)
        f->celdas[idx[i]] = copiar(vals[i]);
    ultima = t->ultima;
    if (t->ultima) t->ultima->sig = f; else t->filas = f;
    t->ultima = f;
    f->seq = t->nseq++;
    t->nfilas++;
    if (!guardar_tabla(t)) {
        if (ultima) ultima->sig = NULL;
        else t->filas = NULL;
        t->ultima = ultima;
        t->nseq--;
        t->nfilas--;
        liberar_fila(t, f);
        execerror("no puedo guardar la fila", s->name);
    }
    MSG("1 fila insertada.\n");
}

/* ---- impresion del resultado de SELECT ---- */

static int ancho(const char *s)                /* ancho visible (cuenta letras UTF-8) */
{
    int n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80)
            n++;
    return n;
}

static void celda_txt(const char *s, int w, int izquierda)
{
    int pad = w - ancho(s), i;
    putchar(' ');
    if (!izquierda) for (i = 0; i < pad; i++) putchar(' ');
    fputs(s, stdout);
    if (izquierda)  for (i = 0; i < pad; i++) putchar(' ');
    fputs(" |", stdout);
}

static void separador(int *w, int n)
{
    int j, k;
    putchar('+');
    for (j = 0; j < n; j++) {
        for (k = 0; k < w[j] + 2; k++) putchar('-');
        putchar('+');
    }
    putchar('\n');
}

/* Comparador para ORDER BY: NULL va primero; empates por orden de insercion */
static int ord_idx, ord_desc;

static int cmp_filas(const void *a, const void *b)
{
    Fila *x = *(Fila **)a, *y = *(Fila **)b;
    Datum dx = x->celdas[ord_idx], dy = y->celdas[ord_idx];
    int r;
    if (dx.tipo == V_NULL || dy.tipo == V_NULL)
        r = (dx.tipo != V_NULL) - (dy.tipo != V_NULL);
    else if (dx.tipo == V_NUM)
        r = (dx.num > dy.num) - (dx.num < dy.num);
    else
        r = strcmp(dx.str, dy.str);
    if (ord_desc)
        r = -r;
    if (r == 0)
        r = (x->seq > y->seq) - (x->seq < y->seq);
    return r;
}

/* SELECT.  En la pila: nombres de las columnas pedidas.
 * Operandos: [0]=codigo de WHERE (o 0)  [1]=fin  [2]=tabla  [3]=ncols
 *            [4]=columna de ORDER BY (o 0)  [5]=1 si DESC
 * (ncols = 0 significa  *   y   ncols = -1 significa  COUNT(*) )      */
void selectcode(void)
{
    Inst *cond = (Inst *)pc[0], *fin = (Inst *)pc[1];
    Symbol *s = (Symbol *)pc[2], *ordcol = (Symbol *)pc[4];
    int ncols = LEEI(pc[3]), desc = LEEI(pc[5]);
    Tabla *t;
    Fila *f, **sel;
    char *nom[MAXCOLS], buf[TEXTO_NUM];
    int idx[MAXCOLS], w[MAXCOLS], n, nsel, i, j;

    t = obtener_tabla(s);
    if (ncols > MAXCOLS)
        execerror("demasiadas columnas", (char *)0);
    if (ncols == 0) {                          /* SELECT * */
        n = t->ncols;
        for (i = 0; i < n; i++) idx[i] = i;
    } else if (ncols > 0) {
        n = ncols;
        for (i = n - 1; i >= 0; i--)
            nom[i] = pop().str;
        for (i = 0; i < n; i++) {
            idx[i] = indice_col(t, nom[i]);
            if (idx[i] < 0)
                execerror("columna desconocida", nom[i]);
        }
    } else {
        n = 0;                                 /* COUNT(*) */
    }
    if (ordcol) {
        ord_idx = indice_col(t, ordcol->name);
        if (ord_idx < 0)
            execerror("columna desconocida", ordcol->name);
        ord_desc = desc;
    }

    verificar_columnas(cond, t);
    nsel = marcar_filas(cond, t);

    if (ncols < 0) {                           /* COUNT(*): una sola celda */
        snprintf(buf, sizeof(buf), "%d", nsel);
        w[0] = ancho(buf) > 5 ? ancho(buf) : 5;
        separador(w, 1);
        fputs("|", stdout); celda_txt("count", w[0], 1); putchar('\n');
        separador(w, 1);
        fputs("|", stdout); celda_txt(buf, w[0], 0);    putchar('\n');
        separador(w, 1);
        printf("(1 fila)\n");
        pc = fin;
        return;
    }

    sel = emalloc(((size_t)nsel + 1) * sizeof(*sel));
    i = 0;
    for (f = t->filas; f; f = f->sig)
        if (f->marca)
            sel[i++] = f;
    if (ordcol)
        qsort(sel, nsel, sizeof(Fila *), cmp_filas);

    for (j = 0; j < n; j++) {                  /* anchos de columna */
        w[j] = ancho(t->cols[idx[j]].nombre);
        for (i = 0; i < nsel; i++) {
            int k = ancho(texto(sel[i]->celdas[idx[j]], buf));
            if (k > w[j]) w[j] = k;
        }
    }
    separador(w, n);
    putchar('|');
    for (j = 0; j < n; j++)
        celda_txt(t->cols[idx[j]].nombre, w[j], 1);
    putchar('\n');
    separador(w, n);
    for (i = 0; i < nsel; i++) {
        putchar('|');
        for (j = 0; j < n; j++)
            celda_txt(texto(sel[i]->celdas[idx[j]], buf), w[j],
                      t->cols[idx[j]].tipo == C_TEXT);
        putchar('\n');
    }
    separador(w, n);
    printf("(%d fila%s)\n", nsel, S(nsel));
    free(sel);
    pc = fin;                                  /* seguir con la siguiente sentencia */
}

/* SET del UPDATE: en la pila vienen (valor, nombre) por cada asignacion.
 * Primero se calculan TODOS los valores y luego se asignan, asi
 * "SET a = b, b = a" intercambia bien.  Operandos: [0]=cuantas asignaciones */
void setcols(void)
{
    int n = LEEI(*pc++);
    Datum val[MAXCOLS], nuevo[MAXCOLS];
    int idx[MAXCOLS], i;

    if (n > MAXCOLS)
        execerror("demasiadas asignaciones", (char *)0);
    for (i = n - 1; i >= 0; i--) {
        Datum nm = pop();
        val[i] = pop();
        idx[i] = indice_col(cur_tabla, nm.str);
        if (idx[i] < 0)
            execerror("columna desconocida", nm.str);
        validar(&cur_tabla->cols[idx[i]], val[i]);
    }
    if (simulando)                             /* pasada de prueba: no escribir */
        return;
    for (i = 0; i < n; i++)
        nuevo[i] = copiar(val[i]);
    for (i = 0; i < n; i++) {
        liberar(cur_fila->celdas[idx[i]]);
        cur_fila->celdas[idx[i]] = nuevo[i];
    }
}

/* UPDATE.  Operandos: [0]=cuerpo (asignaciones)  [1]=WHERE (o 0)  [2]=fin  [3]=tabla
 * Se recorre DOS veces: la 1a solo valida (si hay error no se toca nada),
 * la 2a aplica los cambios.                                           */
void updatecode(void)
{
    Inst *cuerpo = (Inst *)pc[0], *cond = (Inst *)pc[1], *fin = (Inst *)pc[2];
    Symbol *s = (Symbol *)pc[3];
    Tabla *t = obtener_tabla(s);
    Fila *f;
    Tabla *anterior = NULL;
    int pasada, n = 0;

    verificar_columnas(cuerpo, t);
    verificar_columnas(cond, t);
    n = marcar_filas(cond, t);
    for (pasada = 0; pasada < 2; pasada++) {
        if (pasada == 1)
            anterior = copiar_tabla(t);
        simulando = (pasada == 0);
        for (f = t->filas; f; f = f->sig)
            if (f->marca) {
                cur_tabla = t;
                cur_fila = f;
                execute(cuerpo);               /* calcula y asigna las columnas */
            }
    }
    simulando = 0;
    cur_tabla = 0;
    cur_fila = 0;
    confirmar_cambios(s, anterior);
    MSG("%d fila%s actualizada%s.\n", n, S(n), S(n));
    pc = fin;
}

/* DELETE.  Operandos: [0]=WHERE (o 0)  [1]=fin  [2]=tabla
 * Tambien en dos pasadas: primero se marcan, luego se borran.          */
void deletecode(void)
{
    Inst *cond = (Inst *)pc[0], *fin = (Inst *)pc[1];
    Symbol *s = (Symbol *)pc[2];
    Tabla *t = obtener_tabla(s);
    Tabla *anterior;
    Fila *f, *prev = 0, *sig;
    int n;

    verificar_columnas(cond, t);
    n = marcar_filas(cond, t);
    anterior = copiar_tabla(t);
    for (f = t->filas; f; f = sig) {           /* pasada 2: desligar y liberar */
        sig = f->sig;
        if (f->marca) {
            if (prev) prev->sig = sig; else t->filas = sig;
            if (t->ultima == f) t->ultima = prev;
            liberar_fila(t, f);
            t->nfilas--;
        } else {
            prev = f;
        }
    }
    confirmar_cambios(s, anterior);
    MSG("%d fila%s eliminada%s.\n", n, S(n), S(n));
    pc = fin;
}

/* ---- SHOW TABLES / DESCRIBE: consultan el catalogo ---- */

static int cmp_simbolos(const void *a, const void *b)
{
    return strcmp((*(Symbol **)a)->name, (*(Symbol **)b)->name);
}

/* Devuelve (en memoria nueva) los simbolos que son tablas, ordenados por nombre */
static Symbol **tablas_ordenadas(int *n)
{
    Symbol *sp, **v;
    int i = 0;
    *n = 0;
    for (sp = symlist; sp; sp = sp->next)
        if (sp->type == TABNAME) (*n)++;
    v = (Symbol **)emalloc((*n + 1) * sizeof(Symbol *));
    for (sp = symlist; sp; sp = sp->next)
        if (sp->type == TABNAME) v[i++] = sp;
    qsort(v, *n, sizeof(Symbol *), cmp_simbolos);
    return v;
}

void showtables(void)
{
    Symbol **v;
    int n, i;
    v = tablas_ordenadas(&n);
    if (n == 0) {
        printf("No hay tablas.\n");
    } else {
        printf("Tablas:\n");
        for (i = 0; i < n; i++) {
            Tabla *t = v[i]->u.tabla;
            printf("  %-16s (%d columna%s, %d fila%s)\n", t->nombre,
                   t->ncols, S(t->ncols), t->nfilas, S(t->nfilas));
        }
    }
    free(v);
}

static char *nombres_tipo[] = { "", "INT", "FLOAT", "TEXT" };

/* SAVE 'archivo': escribe la base como un script SQL (CREATE + INSERT),
 * que despues se recupera con LOAD.  Operandos: [0]=constante (nombre)  */
void savecode(void)
{
    Symbol *c = (Symbol *)*pc++;
    Symbol **v;
    int n, i, error;
    FILE *fp;

    v = tablas_ordenadas(&n);
    fp = fopen(c->u.str, "w");
    if (fp == NULL) {
        free(v);
        execerror("no puedo escribir el archivo", c->u.str);
    }
    fprintf(fp, "-- respaldo de MiniSQL (se recupera con LOAD)\n");
    for (i = 0; i < n; i++)
        escribir_tabla(fp, v[i]->u.tabla);
    error = ferror(fp);
    if (fclose(fp) == EOF)
        error = 1;
    free(v);
    if (error)
        execerror("error al guardar el archivo", c->u.str);
    printf("Base guardada en '%s' (%d tabla%s).\n", c->u.str, n, S(n));
}

/* LOAD 'archivo': solo anota el nombre; run() (en sql.y) lo ejecuta
 * como script cuando termina esta sentencia.                          */
void loadcode(void)
{
    Symbol *c = (Symbol *)*pc++;
    cargar_pendiente = c->u.str;
}

void describecode(void)
{
    Symbol *s = (Symbol *)*pc++;
    Tabla *t = obtener_tabla(s);
    int i;
    printf("Tabla %s\n", t->nombre);
    for (i = 0; i < t->ncols; i++)
        printf("  %-16s %s\n", t->cols[i].nombre, nombres_tipo[t->cols[i].tipo]);
}

void settrace(void)
{
    trace = LEEI(*pc++);
    printf("Traza %s.\n", trace ? "activada" : "desactivada");
}

/* ================================================================== */
/*  Depuracion: listado del codigo generado y traza de ejecucion       */
/* ================================================================== */

/* Para cada instruccion: nombre y "firma" de sus operandos en linea
 *   S=tabla  N=nombre  C=constante  I=entero  P=direccion de codigo  */
static struct { Inst f; char *nombre; char *ops; } tabla_inst[] = {
    { constpush,    "constpush",  "C"    }, { nullpush,   "nullpush",  ""     },
    { namepush,     "namepush",   "N"    }, { typepush,   "typepush",  "I"    },
    { colpush,      "colpush",    "N"    },
    { add,          "add",        ""     }, { sub,        "sub",       ""     },
    { mul,          "mul",        ""     }, { div_,       "div",       ""     },
    { negate,       "negate",     ""     },
    { gt,           "gt",         ""     }, { ge,         "ge",        ""     },
    { lt,           "lt",         ""     }, { le,         "le",        ""     },
    { eq,           "eq",         ""     }, { ne,         "ne",        ""     },
    { and,          "and",        ""     }, { or,         "or",        ""     },
    { not,          "not",        ""     },
    { isnull,       "isnull",     ""     }, { isnotnull,  "isnotnull", ""     },
    { createcode,   "create",     "SI"   }, { dropcode,   "drop",      "S"    },
    { insertcode,   "insert",     "SII"  }, { selectcode, "select",    "PPSIOI" },
    { updatecode,   "update",     "PPPS" }, { deletecode, "delete",    "PPS"  },
    { setcols,      "setcols",    "I"    }, { showtables, "showtables",""     },
    { describecode, "describe",   "S"    }, { settrace,   "settrace",  "I"    },
    { savecode,     "save",       "C"    }, { loadcode,   "load",      "C"    },
    { 0, 0, 0 }
};

static int buscar_inst(Inst f)
{
    int i;
    for (i = 0; tabla_inst[i].f; i++)
        if (tabla_inst[i].f == f)
            return i;
    return -1;
}

/* Las referencias de columna deben ser validas incluso en tablas vacias. */
static void verificar_columnas(Inst *p, Tabla *t)
{
    while (p && *p != STOP) {
        Inst f = *p++;
        int k = buscar_inst(f);
        if (k < 0)
            execerror("instruccion desconocida", NULL);
        if (f == colpush || f == namepush) {
            Symbol *s = (Symbol *)*p;
            if (indice_col(t, s->name) < 0)
                execerror("columna desconocida", s->name);
        }
        p += strlen(tabla_inst[k].ops);
    }
}

void listar_codigo(void)                       /* muestra prog[] ya generado */
{
    Inst *p = prog;
    printf("--- codigo generado ---\n");
    while (p < progp) {
        int k, dir = (int)(p - prog);
        char *o;
        if (*p == STOP) {
            printf("%04d  STOP\n", dir);
            p++;
            continue;
        }
        k = buscar_inst(*p);
        if (k < 0) {
            printf("%04d  ???\n", dir);
            p++;
            continue;
        }
        printf("%04d  ", dir);
        printf(*tabla_inst[k].ops ? "%-10s" : "%s", tabla_inst[k].nombre);
        p++;
        for (o = tabla_inst[k].ops; *o; o++, p++) {
            switch (*o) {
            case 'S': case 'N':
                printf(" %s", ((Symbol *)*p)->name);
                break;
            case 'O':                          /* simbolo opcional */
                printf(" %s", *p ? ((Symbol *)*p)->name : "-");
                break;
            case 'C': {
                Symbol *c = (Symbol *)*p;
                if (c->type == NUMBER) printf(" %.10g", c->u.num);
                else                   printf(" '%s'", c->u.str);
                break; }
            case 'I':
                printf(" %d", LEEI(*p));
                break;
            case 'P':
                if (*p == STOP) printf(" -");
                else            printf(" @%04d", (int)((Inst *)*p - prog));
                break;
            }
        }
        printf("\n");
    }
    printf("-----------------------\n");
}

static void traza(Inst *p)                     /* una linea por instruccion ejecutada */
{
    int k = buscar_inst(*p);
    Datum *d;
    char buf[TEXTO_NUM];
    printf("%*s%04d  %-10s pila=[", nivel * 2, "", (int)(p - prog),
           k >= 0 ? tabla_inst[k].nombre : "???");
    for (d = stack; d < stackp; d++) {
        if (d != stack) printf(", ");
        if (d->tipo == V_STR) printf("'%s'", d->str);
        else                  printf("%s", texto(*d, buf));
    }
    printf("]\n");
}
