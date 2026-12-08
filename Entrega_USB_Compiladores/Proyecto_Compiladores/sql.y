%{
/* sql.y  --  MiniSQL: gramatica + generacion de codigo + analizador lexico.
 *
 * Mismo esquema que hoc6.y:
 *   1) yyparse() reconoce UNA sentencia terminada en ';'
 *   2) mientras la reconoce, las acciones GENERAN CODIGO para la maquina
 *      de pila (arreglo prog[]), llamando a code()
 *   3) al llegar al ';' se acepta la sentencia y run() EJECUTA ese codigo
 */
#include "sql.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <setjmp.h>
#include <unistd.h>
#include <dirent.h>

#define code2(c1,c2)        code(c1); code(c2)
#define code3(c1,c2,c3)     code(c1); code(c2); code(c3)
#define code4(c1,c2,c3,c4)  code(c1); code(c2); code(c3); code(c4)

int  yylex(void);
void yyerror(char *s);
void init(void);
static void warning(const char *s, const char *t);
static int sentencia_lista;
%}

%union {
    Symbol *sym;        /* apuntador a la tabla de simbolos        */
    Inst   *inst;       /* direccion de una instruccion de maquina */
    int     n;          /* contadores y tipos de columna           */
    struct Orden ord;   /* resultado de ORDER BY                   */
}

%token <sym> NUMBER STRING IDENT TABNAME
%token CREATE TABLE DROP INSERT INTO VALUES SELECT FROM WHERE
%token UPDATE SET DELETE SHOW TABLES DESCRIBE TRACE ON OFF
%token TK_INT TK_FLOAT TK_TEXT NULO IS
%token ORDER BY ASC DESC COUNT SAVE LOAD

%type <inst> expr where_opt selhead
%type <sym>  ident
%type <n>    tipo coldefs idlist exprlist asiglist selcols collist dir
%type <ord>  order_opt

/* precedencia: de menor a mayor */
%left   OR
%left   AND
%right  NOT
%nonassoc EQ NE LT LE GT GE IS
%left   '+' '-'
%left   '*' '/'
%left   UNARYMINUS
%%

/* ================= SENTENCIAS ================= */

list:     /* nada */
        | list ';'
        | list stmt ';'   { code(STOP); sentencia_lista = 1; YYACCEPT; }
        | list error ';'  { YYABORT; }
        ;

stmt:     create | drop | insert | select | update | delete
        | show | describe | trace | save | load
        ;

/* ---- CREATE TABLE t (col tipo, ...) ---- */
create:   CREATE TABLE ident '(' coldefs ')'
              { code3(createcode, (Inst)$3, ARGI($5)); }
        ;
coldefs:  coldef              { $$ = 1; }
        | coldefs ',' coldef  { $$ = $1 + 1; }
        ;
coldef:   ident tipo   /* mete en la pila: nombre y tipo de la columna */
              { code2(namepush, (Inst)$1); code2(typepush, ARGI($2)); }
        ;
tipo:     TK_INT   { $$ = C_INT; }
        | TK_FLOAT { $$ = C_FLOAT; }
        | TK_TEXT  { $$ = C_TEXT; }
        ;

/* ---- DROP TABLE t ---- */
drop:     DROP TABLE ident   { code2(dropcode, (Inst)$3); }
        ;

/* ---- INSERT INTO t [(cols)] VALUES (v1, v2, ...) ---- */
insert:   INSERT INTO ident VALUES '(' exprlist ')'
              { code4(insertcode, (Inst)$3, ARGI(0), ARGI($6)); }
        | INSERT INTO ident '(' idlist ')' VALUES '(' exprlist ')'
              { code4(insertcode, (Inst)$3, ARGI($5), ARGI($9)); }
        ;
idlist:   ident               { code2(namepush, (Inst)$1); $$ = 1; }
        | idlist ',' ident    { code2(namepush, (Inst)$3); $$ = $1 + 1; }
        ;
exprlist: expr                { $$ = 1; }
        | exprlist ',' expr   { $$ = $1 + 1; }
        ;

/* ---- SELECT * | c1, c2 | COUNT(*)  FROM t [WHERE cond] [ORDER BY c [ASC|DESC]] ----
 * Igual que "while" en hoc: se reserva una CABECERA con huecos y se
 * rellenan cuando ya se conoce el codigo de la condicion:
 *   h[0]=selectcode h[1]=cond h[2]=fin h[3]=tabla h[4]=ncols
 *   h[5]=columna del ORDER BY (o 0)  h[6]=1 si es DESC               */
select:   selhead where_opt order_opt
              { Inst *h = $1;
                h[1] = (Inst)$2;          /* codigo de la condicion   */
                h[2] = (Inst)progp;       /* siguiente sentencia      */
                h[5] = (Inst)$3.col;
                h[6] = ARGI($3.desc); }
        ;
selhead:  SELECT selcols FROM ident
              { $$ = code(selectcode);
                code4(STOP, STOP, (Inst)$4, ARGI($2));
                code2(STOP, ARGI(0)); }
        ;
selcols:  '*'                 { $$ = 0; }
        | COUNT '(' '*' ')'   { $$ = -1; }        /* -1 = contar filas */
        | collist
        ;
collist:  ident               { code2(namepush, (Inst)$1); $$ = 1; }
        | collist ',' ident   { code2(namepush, (Inst)$3); $$ = $1 + 1; }
        ;
order_opt: /* nada */         { $$.col = 0; $$.desc = 0; }
        | ORDER BY ident dir  { $$.col = $3; $$.desc = $4; }
        ;
dir:      /* nada */          { $$ = 0; }
        | ASC                 { $$ = 0; }
        | DESC                { $$ = 1; }
        ;

/* ---- UPDATE t SET c = expr, ... [WHERE cond] ----
 *     h[0]=updatecode h[1]=cuerpo h[2]=cond h[3]=fin h[4]=tabla        */
update:   UPDATE ident SET
              { $<inst>$ = code(updatecode);
                code4(STOP, STOP, STOP, (Inst)$2); }
          asiglist
              { code2(setcols, ARGI($5)); code(STOP); }   /* fin del cuerpo */
          where_opt
              { Inst *h = $<inst>4;
                h[1] = (Inst)(h + 5);     /* el cuerpo empieza tras la cabecera */
                h[2] = (Inst)$7;
                h[3] = (Inst)progp; }
        ;
asiglist: asig                { $$ = 1; }
        | asiglist ',' asig   { $$ = $1 + 1; }
        ;
asig:     ident EQ expr       { code2(namepush, (Inst)$1); }
        ;

/* ---- DELETE FROM t [WHERE cond] ----
 *     h[0]=deletecode h[1]=cond h[2]=fin h[3]=tabla                    */
delete:   DELETE FROM ident
              { $<inst>$ = code(deletecode);
                code3(STOP, STOP, (Inst)$3); }
          where_opt
              { Inst *h = $<inst>4;
                h[1] = (Inst)$5;
                h[2] = (Inst)progp; }
        ;

/* ---- extras de consulta del catalogo y depuracion ---- */
show:     SHOW TABLES         { code(showtables); }
        ;
describe: DESCRIBE ident      { code2(describecode, (Inst)$2); }
        ;
trace:    TRACE ON            { code2(settrace, ARGI(1)); }
        | TRACE OFF           { code2(settrace, ARGI(0)); }
        ;

/* ---- persistencia: SAVE 'archivo';  LOAD 'archivo'; ---- */
save:     SAVE STRING         { code2(savecode, (Inst)$2); }
        ;
load:     LOAD STRING         { code2(loadcode, (Inst)$2); }
        ;

/* ---- WHERE opcional: devuelve el inicio de su codigo (o 0) ---- */
where_opt: /* nada */         { $$ = 0; }
        | WHERE expr          { code(STOP); $$ = $2; }
        ;

/* ================= EXPRESIONES ================= */
/* Cada regla deja en $$ la direccion de su PRIMERA instruccion. */

ident:    IDENT | TABNAME ;

expr:     NUMBER              { $$ = code2(constpush, (Inst)$1); }
        | STRING              { $$ = code2(constpush, (Inst)$1); }
        | NULO                { $$ = code(nullpush); }
        | ident               { $$ = code2(colpush, (Inst)$1); }
        | '(' expr ')'        { $$ = $2; }
        | expr '+' expr       { code(add); }
        | expr '-' expr       { code(sub); }
        | expr '*' expr       { code(mul); }
        | expr '/' expr       { code(div_); }
        | '-' expr %prec UNARYMINUS   { $$ = $2; code(negate); }
        | expr GT expr        { code(gt); }
        | expr GE expr        { code(ge); }
        | expr LT expr        { code(lt); }
        | expr LE expr        { code(le); }
        | expr EQ expr        { code(eq); }
        | expr NE expr        { code(ne); }
        | expr AND expr       { code(and); }
        | expr OR expr        { code(or); }
        | NOT expr            { $$ = $2; code(not); }
        | expr IS NULO        { code(isnull); }
        | expr IS NOT NULO    { code(isnotnull); }
        ;
%%

/* ===================== fin de la gramatica ===================== */

static const char *progname;
static int lineno = 1;
static jmp_buf *recuperacion;
static const char *infile;
static FILE *fin;
static int lexerr;
static int fallo_programa;

/* ---------------- analizador lexico (a mano, como en hoc) -------- */

static int follow(int expect, int ifyes, int ifno)  /* mira un caracter adelante */
{
    int c = getc(fin);
    if (c == expect)
        return ifyes;
    ungetc(c, fin);
    return ifno;
}

static int lexerror(const char *msg)   /* error lexico: se avisa y se   */
{                                      /* devuelve un token invalido    */
    warning(msg, (char *)0);
    lexerr = 1;
    return '?';
}

static int leer_numero(int c)
{
    char texto[128], *fin_numero;
    size_t usados = 0;
    int largo = 0, anterior = 0;
    double valor;

    do {
        if (usados < sizeof(texto) - 1)
            texto[usados++] = (char)c;
        else
            largo = 1;
        anterior = c;
        c = getc(fin);
    } while (isdigit(c) || c == '.' || c == 'e' || c == 'E'
             || ((c == '+' || c == '-') && (anterior == 'e' || anterior == 'E')));
    ungetc(c, fin);
    if (largo)
        return lexerror("literal numerico demasiado largo");
    texto[usados] = '\0';
    errno = 0;
    valor = strtod(texto, &fin_numero);
    if (*fin_numero)
        return lexerror("literal numerico invalido");
    if (!isfinite(valor) || (errno == ERANGE && valor == 0))
        return lexerror("literal numerico fuera de rango");
    yylval.sym = instalar_cte(NUMBER);
    yylval.sym->u.num = valor;
    return NUMBER;
}

int yylex(void)
{
    int c;

    for (;;) {                         /* saltar blancos y comentarios -- */
        while ((c = getc(fin)) == ' ' || c == '\t' || c == '\r' || c == '\n')
            if (c == '\n')
                lineno++;
        if (c == '-') {
            int c2 = getc(fin);
            if (c2 == '-') {           /* comentario hasta fin de linea */
                while ((c = getc(fin)) != '\n' && c != EOF)
                    ;
                if (c == '\n')
                    lineno++;
                if (c == EOF)
                    return 0;
                continue;
            }
            ungetc(c2, fin);
        }
        break;
    }
    if (c == EOF)
        return 0;

    if (isdigit(c))
        return leer_numero(c);

    if (isalpha(c) || c == '_') {      /* IDENTIFICADOR o PALABRA CLAVE */
        Symbol *s;
        char sbuf[64];
        size_t usados = 0;
        int largo = 0;
        do {
            if (usados < sizeof(sbuf) - 1)
                sbuf[usados++] = (char)tolower(c);
            else
                largo = 1;
            c = getc(fin);
        } while (isalnum(c) || c == '_');
        ungetc(c, fin);
        if (largo)
            return lexerror("identificador demasiado largo");
        sbuf[usados] = '\0';
        if ((s = lookup(sbuf)) == 0)
            s = install(sbuf, UNDEF);
        yylval.sym = s;
        return s->type == UNDEF ? IDENT : s->type;
    }

    if (c == '\'') {                   /* CADENA 'texto'  ('' = comilla) */
        char sbuf[MAXTEXTO + 1];
        size_t k = 0;
        int largo = 0, nulo = 0;
        for (;;) {
            c = getc(fin);
            if (c == '\'') {
                int c2 = getc(fin);
                if (c2 == '\'') { c = '\''; }      /* comilla escapada   */
                else { ungetc(c2, fin); break; }
            } else if (c == '\n' || c == EOF) {
                ungetc(c, fin);
                lexerror("cadena sin cerrar");
                return ';';            /* damos por terminada la sentencia
                                          para no tragarnos la siguiente */
            }
            if (c == '\0')
                nulo = 1;
            if (k < sizeof(sbuf) - 1)
                sbuf[k++] = (char)c;
            else
                largo = 1;
        }
        if (largo)
            return lexerror("cadena demasiado larga");
        if (nulo)
            return lexerror("caracter nulo en cadena");
        sbuf[k] = '\0';
        yylval.sym = instalar_cte(STRING);
        yylval.sym->u.str = strcpy((char *)emalloc(k + 1), sbuf);
        return STRING;
    }

    switch (c) {                       /* OPERADORES de 1 o 2 caracteres */
    case '=':  return EQ;
    case '<':  { int c2 = getc(fin);
                 if (c2 == '=') return LE;
                 if (c2 == '>') return NE;
                 ungetc(c2, fin); return LT; }
    case '>':  return follow('=', GE, GT);
    case '!':  return follow('=', NE, '!');
    case 0:    return lexerror("caracter nulo inesperado");
    default:   return c;               /* ( ) , ; + - * /  etc.         */
    }
}

/* ---------------- errores ---------------- */

void yyerror(char *s)                  /* error de sintaxis (lo llama yacc) */
{
    (void)s;
    if (!lexerr)
        warning("error de sintaxis", NULL);
}

static void warning(const char *s, const char *t)
{
    fallo_programa = 1;
    fprintf(stderr, "%s: %s", progname, s);
    if (t)
        fprintf(stderr, " '%s'", t);
    if (infile)
        fprintf(stderr, " en %s", infile);
    fprintf(stderr, " (linea %d)\n", lineno);
}

_Noreturn void execerror(const char *s, const char *t)
{                                      /* solo la sentencia actual        */
    warning(s, t);
    if (!recuperacion)
        exit(EXIT_FAILURE);
    longjmp(*recuperacion, 1);
}

/* ---------------- programa principal (igual que hoc) ---------------- */

static int interactivo(void)
{
    return fin == stdin && isatty(STDIN_FILENO);
}

char *cargar_pendiente = 0;            /* lo pone LOAD; lo atiende run()  */
int   silencio = 0;                    /* profundidad de LOAD            */
enum { MAX_CARGAS = 16 };

static int run(void);

/* LOAD: ejecuta otro archivo como si fuera un script, y regresa al
 * archivo original.  Se guarda y restaura todo el estado de entrada.  */
static int incluir(const char *nombre)
{
    FILE *fin0 = fin;
    const char *infile0 = infile;
    int linea0 = lineno, correcto;
    FILE *f;

    if (silencio >= MAX_CARGAS) {
        warning("demasiadas cargas anidadas", nombre);
        return 0;
    }
    f = fopen(nombre, "r");
    if (f == NULL) {
        warning("no puedo abrir el archivo", nombre);
        return 0;
    }
    fin = f;
    infile = nombre;
    lineno = 1;
    silencio++;
    correcto = run();
    fclose(f);
    fin = fin0;
    infile = infile0;
    lineno = linea0;
    silencio--;
    if (correcto && !restaurando)
        printf("Archivo '%s' cargado.\n", nombre);
    else if (!correcto)
        printf("Carga interrumpida por un error en '%s'.\n", nombre);
    return correcto;
}

static int comparar_archivos(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int restaurar_almacen(const char *directorio)
{
    DIR *carpeta = opendir(directorio);
    struct dirent *entrada;
    char **archivos = NULL;
    size_t n = 0, i;
    int correcto = 1, traza_anterior = trace;
    if (!carpeta) {
        warning("no puedo leer el directorio de tablas", directorio);
        return 0;
    }
    while ((entrada = readdir(carpeta)) != NULL) {
        size_t largo = strlen(entrada->d_name);
        char **ampliado;
        if (largo <= 4 || strcmp(entrada->d_name + largo - 4, ".tbl") != 0)
            continue;
        ampliado = realloc(archivos, (n + 1) * sizeof(*archivos));
        if (!ampliado)
            execerror("sin memoria al cargar tablas", NULL);
        archivos = ampliado;
        size_t espacio = strlen(directorio) + largo + 2;
        archivos[n] = emalloc(espacio);
        snprintf(archivos[n++], espacio, "%s/%s", directorio, entrada->d_name);
    }
    closedir(carpeta);
    if (n > 1)
        qsort(archivos, n, sizeof(*archivos), comparar_archivos);
    restaurando = 1;
    trace = 0;
    for (i = 0; i < n; i++) {
        if (correcto && !incluir(archivos[i]))
            correcto = 0;
        free(archivos[i]);
    }
    free(archivos);
    trace = traza_anterior;
    restaurando = 0;
    return correcto;
}

static int run(void)                   /* ejecutar hasta fin de archivo   */
{
    jmp_buf punto;
    jmp_buf *anterior = recuperacion;
    int correcto;

    recuperacion = &punto;
    if (setjmp(punto) != 0) {
        if (silencio)
            goto fallo;
    }
    for (;;) {
        int analisis;
        cargar_pendiente = NULL;
        liberar_constantes();
        initcode();
        lexerr = 0;
        sentencia_lista = 0;
        if (interactivo()) {
            printf("sql> ");
            fflush(stdout);
        }
        analisis = yyparse();
        if (ferror(fin)) {
            warning("error al leer la entrada", NULL);
            goto fallo;
        }
        if (lexerr || analisis != 0) {
            if (silencio)
                goto fallo;
            if (feof(fin))
                break;
            continue;
        }
        if (!sentencia_lista)
            break;
        if (trace)
            listar_codigo();
        execute(prog);
        fflush(stdout);
        if (cargar_pendiente) {
            /* La ejecucion interna libera los literales de la sentencia LOAD. */
            char archivo[MAXTEXTO + 1];
            strcpy(archivo, cargar_pendiente);
            if (!incluir(archivo) && silencio)
                goto fallo;
        }
    }
    correcto = 1;
    goto salir;
fallo:
    correcto = 0;
salir:
    cargar_pendiente = NULL;
    liberar_constantes();
    recuperacion = anterior;
    return correcto;
}

int main(int argc, char **argv)
{
    static char *stdinonly[] = { "-" };
    int i = 1;
    const char *directorio = "datos";

    progname = argv[0];
    while (i < argc && strcmp(argv[i], "-") != 0 && argv[i][0] == '-') {
        if (strcmp(argv[i], "-t") == 0) {
            trace = 1;
        } else if (strcmp(argv[i], "--memoria") == 0) {
            directorio = NULL;
        } else if (strcmp(argv[i], "--datos") == 0 && i + 1 < argc) {
            directorio = argv[++i];
        } else {
            fprintf(stderr, "Uso: %s [-t] [--memoria | --datos carpeta] [archivo.sql ... | -]\n", progname);
            return EXIT_FAILURE;
        }
        i++;
    }
    if (i == argc) {                   /* sin archivos: leer de teclado   */
        argv = stdinonly;
        i = 0;
        argc = 1;
    }
    init();
    if (directorio) {
        abrir_almacen(directorio);
        if (!restaurar_almacen(directorio)) {
            liberar_simbolos();
            return EXIT_FAILURE;
        }
    }
    for (; i < argc; i++) {
        const char *archivo = argv[i];
        lineno = 1;
        infile = NULL;
        if (strcmp(archivo, "-") == 0) {
            fin = stdin;
        } else {
            fin = fopen(archivo, "r");
            if (!fin) {
                warning("no puedo abrir el archivo", archivo);
                continue;
            }
            infile = archivo;
        }
        if (interactivo())
            printf("MiniSQL  (sentencias terminadas en ';', Ctrl-D para salir)\n");
        run();
        if (fin != stdin)
            fclose(fin);
    }
    liberar_simbolos();
    return fallo_programa ? EXIT_FAILURE : EXIT_SUCCESS;
}
