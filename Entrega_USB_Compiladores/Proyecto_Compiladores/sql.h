/* sql.h  --  Declaraciones comunes de MiniSQL  (equivalente a hoc.h)  */
#ifndef SQL_H
#define SQL_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

/* ------------------------------------------------------------------ */
/*  1. MAQUINA DE PILA: una instruccion es un apuntador a funcion      */
/* ------------------------------------------------------------------ */
typedef void (*Inst)(void);
#define STOP ((Inst)0)                 /* marca de fin de codigo        */

/* Operandos "en linea" (enteros) dentro del arreglo de instrucciones  */
#define ARGI(n)  ((Inst)(intptr_t)(n)) /* meter un entero como operando */
#define LEEI(x)  ((int)(intptr_t)(x))  /* sacarlo de nuevo              */

/* ------------------------------------------------------------------ */
/*  2. TABLA DE SIMBOLOS (sirve tambien como CATALOGO de tablas)       */
/* ------------------------------------------------------------------ */
#define UNDEF 1                        /* identificador aun sin uso     */

struct Tabla;                          /* se define mas abajo           */

typedef struct Symbol {
    char   *name;
    short   type;                      /* UNDEF, TABNAME, NUMBER, STRING
                                          o el token de una palabra clave */
    union {
        double        num;             /* NUMBER : constante numerica   */
        char         *str;             /* STRING : constante de texto   */
        struct Tabla *tabla;           /* TABNAME: la tabla en memoria  */
    } u;
    struct Symbol *next;
} Symbol;

Symbol *install(char *s, int t);       /* agrega a la tabla de simbolos */
Symbol *lookup(char *s);               /* busca por nombre              */
Symbol *instalar_cte(int t);           /* constante (no entra al catalogo) */
void liberar_constantes(void);
void liberar_simbolos(void);
extern Symbol *symlist;                /* lista de simbolos             */
void   *emalloc(size_t n);

/* ------------------------------------------------------------------ */
/*  3. VALORES: lo que se guarda en la pila y en las celdas            */
/* ------------------------------------------------------------------ */
enum { V_NULL, V_NUM, V_STR };         /* etiqueta del valor            */

typedef struct Datum {
    int    tipo;                       /* V_NULL, V_NUM o V_STR         */
    double num;
    char  *str;
} Datum;

/* ------------------------------------------------------------------ */
/*  4. BASE DE DATOS EN MEMORIA                                        */
/* ------------------------------------------------------------------ */
enum { C_INT = 1, C_FLOAT, C_TEXT };   /* tipos de columna              */
#define MAXCOLS 16
#define MAXTEXTO 255

typedef struct Columna {
    char *nombre;
    int   tipo;
} Columna;

typedef struct Fila {
    Datum        *celdas;              /* un Datum por columna          */
    int           marca;               /* resultado provisional de WHERE */
    long          seq;                 /* orden de insercion (desempate) */
    struct Fila  *sig;
} Fila;

typedef struct Tabla {
    char    *nombre;
    int      ncols;
    Columna  cols[MAXCOLS];
    Fila    *filas, *ultima;
    int      nfilas;
    long     nseq;                     /* contador para Fila.seq        */
} Tabla;

void liberar_tabla(Tabla *t);

/* Almacenamiento de una tabla por archivo datos/<nombre>.tbl. */
extern int restaurando;
void abrir_almacen(const char *directorio);
void cerrar_almacen(void);
int almacen_activo(void);
int guardar_tabla(Tabla *t);
int borrar_archivo_tabla(const char *nombre);
void escribir_tabla(FILE *fp, Tabla *t);

struct Orden {                         /* ORDER BY columna [ASC|DESC]   */
    Symbol *col;                       /* 0 = sin ORDER BY              */
    int     desc;                      /* 1 = descendente               */
};

/* ------------------------------------------------------------------ */
/*  5. CODIGO GENERADO Y EJECUCION  (code.c)                           */
/* ------------------------------------------------------------------ */
extern Inst prog[], *progp, *pc;
extern int  trace;
extern int  silencio;                  /* 1 = no imprimir mensajes (LOAD) */
extern char *cargar_pendiente;         /* archivo pedido por LOAD       */

Inst *code(Inst f);
void  initcode(void);
void  execute(Inst *p);
void  listar_codigo(void);             /* muestra el codigo objeto      */

/* errores (sql.y) */
_Noreturn void execerror(const char *s, const char *t);

/* --- instrucciones: pila / operandos --- */
void constpush(void), nullpush(void), namepush(void), typepush(void);
void colpush(void);
/* --- instrucciones: operadores --- */
void add(void), sub(void), mul(void), div_(void), negate(void);
void gt(void), lt(void), ge(void), le(void), eq(void), ne(void);
void and(void), or(void), not(void), isnull(void), isnotnull(void);
/* --- instrucciones: sentencias SQL --- */
void createcode(void), dropcode(void), insertcode(void);
void selectcode(void), updatecode(void), deletecode(void);
void setcols(void), showtables(void), describecode(void), settrace(void);
void savecode(void), loadcode(void);

#endif
