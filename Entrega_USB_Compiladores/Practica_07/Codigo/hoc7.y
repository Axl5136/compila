%{
/* hoc7.y -- calculadora de numeros grandes con decisiones (if/else), ciclos (while, for)
 *           y FUNCIONES Y PROCEDIMIENTOS, ejecutada en una maquina de pila.
 *
 * CAMBIOS para la Practica 7 (funciones y procedimientos), respecto a la Practica 6
 * (tomados de hoc6 de Kernighan y Pike):
 *   + %union: se agrega la parte  narg  (numero de argumentos / numero de $n)
 *   + tokens FUNCTION, PROCEDURE, RETURN, FUNC, PROC (<sym>) y ARG (<narg>)
 *   + no terminales: defn, procname (<sym>), arglist (<narg>) y begin (<inst>)
 *   + producciones: definicion (func/proc), llamada de funcion (en expr) y de
 *     procedimiento (en stmt), return, lista de argumentos reales y $n
 *     (lectura en expr y asignacion en asgn)
 *   + yylex(): reconoce $n (token ARG); lee de  fin  (archivo o stdin) en vez de stdin
 *   + main(), moreinput() y run() como en hoc6: se pueden dar varios archivos
 *     como argumentos ("-" es la entrada estandar)
 *   + defnonly() ahora es una macro que da el aviso y hace YYERROR (en hoc6 hacia
 *     longjmp y dejaba el resto de la linea sin leer)
 *   + startdef()/abortdef()/enddef(): si una definicion tiene un error de sintaxis se
 *     deshace (en hoc6 la funcion quedaba a medio definir y fallaba al llamarla)
 *   + Todas las acciones que lo piden asignan $$ para evitar apuntadores salvajes
 *   + listo: yyparse() regresa 1 tanto cuando hay una linea lista como cuando se rinde
 *     (fin de archivo dentro de una { sin cerrar); solo en el primer caso se ejecuta
 *     el codigo (en hoc6/P6 se ejecutaba codigo a medias y se caia el programa)
 *
 * Lo que se TOMO de la Practica 6: todo lo demas, sin cambios. No se agregaron cadenas,
 * print con listas ni read de hoc6, porque la practica no los pide.
 *
 * MAPA DE MEMORIA de una llamada  f(a, b):
 *
 *   begin -> inicio del codigo de la llamada
 *   codigo de a ...      (deja un valor en la pila)
 *   codigo de b ...      (deja un valor en la pila)
 *   call  Symbol*f  nargs=2  tipo_esperado=FUNCTION
 *
 * y de la definicion  func f() cuerpo :
 *
 *   cuerpo ...  procret          <- define(f) guarda aqui el inicio y mueve progbase
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <signal.h>
#include <setjmp.h>
#include "hoc.h"

#define code2(c1, c2)     code(c1); code(c2)
#define code3(c1, c2, c3) code(c1); code(c2); code(c3)

/* $, return: solo dentro de una definicion. Da el aviso y entra a la recuperacion de errores. */
#define DEFNONLY(s)  if (!indef) { warning(s, "solo se puede usar dentro de una definicion"); YYERROR; }
#define USOARG(n)    DEFNONLY("$n")  \
                     if ((n) == 0) { warning("argumento $0", "no es valido"); YYERROR; }

int  yylex(void);
int  follow(int expect, int ifyes, int ifno);
void yyerror(const char *s);
void fpecatch(int e);
int  moreinput(void);
void run(void);
void startdef(Symbol *sp, int tipo);
void enddef(void);
void abortdef(void);
extern int indef;
int  listo;                         /* 1 si yyparse() regresa porque hay una linea lista para ejecutar */
%}

%union {
    Symbol *sym;                  /* NUMERO, VAR, BLTIN, INDEF, PRINT, IF, ELSE, WHILE, FOR, FUNCTION, ... */
    Inst   *inst;                 /* direccion en prog[] */
    int     narg;                 /* numero de argumentos (y n de $n) */
}

%token <sym>  NUMERO PRINT VAR BLTIN INDEF WHILE FOR IF ELSE
%token <sym>  FUNCTION PROCEDURE RETURN FUNC PROC
%token <narg> ARG
%type  <inst> stmt asgn expr stmtlist cond while for if begin end
%type  <inst> forini forcond forinc
%type  <sym>  procname defn
%type  <narg> arglist

%right '='
%left  OR
%left  AND
%left  GT GE LT LE EQ NE
%left  '+' '-'
%left  '*' '/'
%left  UMENOS NOT                 /* menos unario: -2^2 = -(2^2) */
%right '^'

%%
list:   /* vacio */
    | list '\n'
    | list defn '\n'   { define($2); enddef(); }        /* confirmar solo tras reconocer la linea completa */
    | list asgn '\n'   { code2(drop, STOP); listo = 1; return 1; }   /* asignar no imprime */
    | list stmt '\n'   { code(STOP); listo = 1; return 1; }
    | list expr '\n'   { code2(print, STOP); listo = 1; return 1; }
    | list error '\n'  { yyerrok; abortdef(); initcode(); } /* descartar el codigo a medias de la linea erronea */
    ;
asgn: VAR '=' expr     { $$ = $3; code3(varpush, (Inst)$1, assign); }
    | ARG '=' expr     { USOARG($1) $$ = $3; code2(argassign, (Inst)(intptr_t)$1); }
    ;
stmt: expr             { $$ = $1; code(drop); }             /* descarta el valor (y lo libera) */
    | RETURN           { DEFNONLY("return") $$ = code(procret); }
    | RETURN expr      { DEFNONLY("return") $$ = $2; code(funcret); }
    | PROCEDURE begin '(' arglist ')'
                       { $$ = $2; code3(call, (Inst)$1, (Inst)(intptr_t)$4); code((Inst)(intptr_t)PROCEDURE); }
    | PRINT expr       { $$ = $2; code(prexpr); }
    | PRINT '(' ')'    { $$ = code(printnl); }
    | while cond stmt end {
            ($1)[1] = (Inst)$3;   /* cuerpo de la iteracion */
            ($1)[2] = (Inst)$4;   /* terminar si la condicion no se cumple */
        }
    | for '(' forini forcond forinc ')' stmt end {
            ($1)[1] = (Inst)$3;   /* inicio       (0 si no hay)                       */
            ($1)[2] = (Inst)$4;   /* condicion    (0 si no hay: siempre verdadera)    */
            ($1)[3] = (Inst)$5;   /* incremento   (0 si no hay)                       */
            ($1)[4] = (Inst)$7;   /* cuerpo de la iteracion                           */
            ($1)[5] = (Inst)$8;   /* siguiente proposicion: salir si la cond. falla   */
        }
    | if cond stmt end {          /* if sin else */
            ($1)[1] = (Inst)$3;   /* parte then */
            ($1)[3] = (Inst)$4;   /* terminar si la condicion no se cumple */
        }
    | if cond stmt end ELSE stmt end {    /* if con parte else */
            ($1)[1] = (Inst)$3;   /* parte then */
            ($1)[2] = (Inst)$6;   /* parte else */
            ($1)[3] = (Inst)$7;   /* terminar */
        }
    | '{' stmtlist '}' { $$ = $2; }
    ;
cond: '(' expr ')'     { code2(tobool, STOP); $$ = $2; }    /* la condicion deja un dval */
    ;
while: WHILE           { $$ = code3(whilecode, STOP, STOP); }
    ;
if:   IF               { $$ = code(ifcode); code3(STOP, STOP, STOP); }
    ;
for:   FOR             { $$ = code(forcode); code3(STOP, STOP, STOP); code2(STOP, STOP); }
    ;                                      /* 5 casillas: inicio, cond, incr, cuerpo, siguiente */
forini: ';'            { $$ = 0; }                          /* for (; ...        sin inicio  */
    | expr ';'         { $$ = $1; code2(drop, STOP); }      /* el valor del inicio se descarta */
    ;
forcond: ';'           { $$ = 0; }                          /* for (...; ; ...)  siempre verdadera */
    | expr ';'         { $$ = $1; code2(tobool, STOP); }    /* deja un dval, como cond de if/while */
    ;
forinc: /* nada */     { $$ = 0; }                          /* for (...; ...; )  sin incremento */
    | expr             { $$ = $1; code2(drop, STOP); }      /* el valor del incremento se descarta */
    ;
begin: /* nada */      { $$ = progp; }                      /* donde empieza el codigo de la llamada */
    ;
end:  /* nada */       { code(STOP); $$ = progp; }
    ;
stmtlist: /* nada */   { $$ = progp; }
    | stmtlist '\n'    { $$ = $1; }
    | stmtlist stmt    { $$ = $1; }
    ;
expr: NUMERO           { $$ = code2(constpush, (Inst)$1); }
    | VAR              { $$ = code3(varpush, (Inst)$1, eval); }
    | ARG              { USOARG($1) $$ = code2(arg, (Inst)(intptr_t)$1); }
    | asgn             { $$ = $1; }
    | FUNCTION begin '(' arglist ')'
                       { $$ = $2; code3(call, (Inst)$1, (Inst)(intptr_t)$4); code((Inst)(intptr_t)FUNCTION); }
    | BLTIN '(' expr ')' { $$ = $3; code2(bltin, (Inst)$1); }
    | '(' expr ')'     { $$ = $2; }
    | expr '+' expr    { code(add); }
    | expr '-' expr    { code(sub); }
    | expr '*' expr    { code(mul); }
    | expr '/' expr    { code(div_); }
    | expr '^' expr    { code(power); }
    | '-' expr %prec UMENOS { $$ = $2; code(negate); }
    | expr GT expr     { code(gt); }
    | expr GE expr     { code(ge); }
    | expr LT expr     { code(lt); }
    | expr LE expr     { code(le); }
    | expr EQ expr     { code(eq); }
    | expr NE expr     { code(ne); }
    | expr AND expr    { code(and_); }
    | expr OR expr     { code(or_); }
    | NOT expr         { $$ = $2; code(not_); }
    ;
defn: FUNC procname    { startdef($2, FUNCTION); }
      '(' ')' stmt     { code(procret); $$ = $2; }
    | PROC procname    { startdef($2, PROCEDURE); }
      '(' ')' stmt     { code(procret); $$ = $2; }
    ;
procname: VAR                                   /* nombre nuevo (o una variable que se redefine) */
    | FUNCTION                                  /* redefinir una funcion */
    | PROCEDURE                                 /* redefinir un procedimiento */
    ;
arglist: /* nada */    { $$ = 0; }
    | expr             { $$ = 1; }
    | arglist ',' expr { $$ = $1 + 1; }
    ;
%%

/* ================= programa principal ================= */

jmp_buf begin;

char  *progname;
int    lineno = 1;
int    indef;                     /* 1 mientras se analiza una definicion de func/proc */
char  *infile;                    /* nombre del archivo de entrada (0 = entrada estandar) */
FILE  *fin;                       /* apuntador al archivo de entrada */
char **gargv;                     /* lista global de argumentos */
int    gargc;
static int previo = '\n';         /* estado del lexer, se reinicia por archivo */
static int salto;
static int inputerror;

int main(int argc, char *argv[])  /* hoc7 */
{
    progname = argv[0];
    if (argc == 1) {              /* simular una lista de argumentos */
        static char *stdinonly[] = { "-" };
        gargv = stdinonly;
        gargc = 1;
    } else {
        gargv = argv + 1;
        gargc = argc - 1;
    }
    init();                       /* instala las palabras clave y los predefinidos */
    while (moreinput())
        run();
    initcode();                   /* libera la pila tambien al terminar */
    return inputerror ? EXIT_FAILURE : EXIT_SUCCESS;
}

int moreinput(void)               /* abrir el siguiente archivo de entrada */
{
    if (fin && fin != stdin)
        fclose(fin);
    fin = NULL;
    while (gargc > 0) {
        --gargc;
        infile = *gargv++;
        lineno = 1;
        previo = '\n';
        salto = 0;
        if (strcmp(infile, "-") == 0) {
            fin = stdin;
            infile = NULL;
        } else if ((fin = fopen(infile, "r")) == NULL) {
            fprintf(stderr, "%s: no se puede abrir %s\n", progname, infile);
            inputerror = 1;
            continue;
        }
        return 1;
    }
    return 0;
}

void run(void)                    /* ejecutar hasta el fin de archivo */
{
    if (setjmp(begin))
        abortdef();              /* tambien si code() agoto la memoria de programa */
    listo = 0;
    signal(SIGFPE, fpecatch);
    for (initcode(); yyparse(); initcode()) {
        if (!listo) {             /* el analizador se rindio (p. ej. fin de archivo con una { sin cerrar): */
            abortdef();           /* no se ejecuta el codigo a medias, se deshace la definicion */
            initcode();
            break;
        }
        listo = 0;
        execute(progbase);        /* progbase: las funciones ya definidas quedan antes */
    }
}

void execerror(const char *s, const char *t)   /* error en ejecucion: avisa y regresa */
{
    warning(s, t);
    longjmp(begin, 0);
}

void execabort(void)              /* igual, pero el mensaje ya lo dio quien detecto el error */
{
    longjmp(begin, 0);
}

void fpecatch(int e)
{
    (void)e;
    execerror("excepcion de punto flotante", (char *)0);
}

/* ---------- definicion de funciones: alta y baja de la entrada en la tabla ---------- */

static Symbol *defsym;            /* simbolo que se esta definiendo */
static Symbol  defsaved;          /* copia de como estaba, por si la definicion falla */

void startdef(Symbol *sp, int tipo)   /* empieza func/proc: el simbolo ya es FUNCTION o PROCEDURE */
{
    defsym   = sp;
    defsaved = *sp;
    sp->type = tipo;              /* ya desde aqui, para que el cuerpo pueda llamarse a si mismo */
    indef = 1;
}

void enddef(void)                 /* la definicion termino bien */
{
    if (defsaved.type == VAR)
        g_libera(defsaved.u.val); /* se libera solo tras confirmar la definicion */
    indef  = 0;
    defsym = NULL;
}

void abortdef(void)               /* error de sintaxis dentro de una definicion: deshacerla */
{
    if (indef && defsym)
        *defsym = defsaved;       /* el simbolo queda como estaba antes */
    indef  = 0;
    defsym = NULL;
}

/* ================= analizador lexico ================= */

int yylex(void)
{
    int c;

    if (salto) { lineno++; salto = 0; }
    while ((c = getc(fin)) == ' ' || c == '\t' || c == '\r')
        ;
    if (c == EOF) {
        if (previo != '\n') { previo = '\n'; return '\n'; }
        return 0;
    }
    previo = c;

    if (isdigit(c)) {             /* numero de cualquier tamano */
        size_t n = 0, cap = 64;
        char *s = emalloc(cap);
        Grande *g;
        do {
            if (n + 2 > cap) {
                cap *= 2;
                s = realloc(s, cap);
                if (!s) { fprintf(stderr, "Error: memoria insuficiente\n"); exit(EXIT_FAILURE); }
            }
            s[n++] = (char)c;
            c = getc(fin);
        } while (isdigit(c));
        ungetc(c, fin);
        s[n] = '\0';
        g = g_desde_cadena(s);
        free(s);
        yylval.sym = install("", NUMERO, g);    /* como hoc4: la constante vive en la tabla */
        return NUMERO;
    }

    if (isalpha(c)) {             /* identificador: VAR, BLTIN, INDEF, FUNCTION, PROCEDURE o palabra clave */
        Symbol *s;
        char sbuf[256], *p = sbuf;
        do {
            if (p < sbuf + sizeof sbuf - 1)     /* no desbordar el buffer */
                *p++ = (char)c;
        } while ((c = getc(fin)) != EOF && isalnum(c));
        ungetc(c, fin);
        *p = '\0';
        if ((s = lookup(sbuf)) == (Symbol *)NULL)
            s = install(sbuf, INDEF, NULL);     /* primera vez que se ve: indefinida */
        yylval.sym = s;
        return s->type == INDEF ? VAR : s->type;    /* VAR, BLTIN, FUNCTION, PROCEDURE, IF, ... */
    }

    if (c == '$') {               /* argumento de una funcion: $1, $2, ... */
        int n = 0;
        while (isdigit(c = getc(fin)))
            if (n < 100000)       /* evitar el desbordamiento de int con digitos de sobra */
                n = 10 * n + c - '0';
        ungetc(c, fin);
        yylval.narg = n;          /* $ sin digitos da 0: lo rechaza la gramatica */
        return ARG;
    }

    switch (c) {                  /* operadores de comparacion y logicos (hoc5) */
    case '>':  return follow('=', GE, GT);
    case '<':  return follow('=', LE, LT);
    case '=':  return follow('=', EQ, '=');
    case '!':  return follow('=', NE, NOT);
    case '|':  return follow('|', OR, '|');
    case '&':  return follow('&', AND, '&');
    case '\n': salto = 1; return '\n';
    default:   return c;          /* + - * / ^ ( ) { } ; , lo demas lo rechaza el parser */
    }
}

int follow(int expect, int ifyes, int ifno)   /* buscar >=, <=, ==, !=, ||, && */
{
    int c = getc(fin);
    if (c == expect)
        return ifyes;
    ungetc(c, fin);
    return ifno;
}

void warning(const char *s, const char *t)
{
    fprintf(stderr, "%s: %s", progname, s);
    if (t)
        fprintf(stderr, " %s", t);
    if (infile)
        fprintf(stderr, " en %s", infile);
    fprintf(stderr, " cerca de la linea %d\n", lineno);
}

void yyerror(const char *s)       /* llamada por yyparse ante un error */
{
    warning(s, (char *)0);
}
