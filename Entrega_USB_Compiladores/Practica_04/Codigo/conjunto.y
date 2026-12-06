%{
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <setjmp.h>
#include "hoc.h"

#define code2(c1, c2)     code(c1); code(c2)
#define code3(c1, c2, c3) code(c1); code(c2); code(c3)

void yyerror(char *s);
int yylex(void);
int yyparse(void);
void warning(char *s, char *t);
%}

%union {
    int num;
    Conjunto *conj;
    Symbol *sym;
    Inst *inst;
}

%token <num> NUMBER
%token <sym> VAR BLTIN INDEF
%token AL EQ SUBSET
%type <conj> conjunto lista
%type <inst> exp asgn

%right '='
%nonassoc EQ SUBSET
%left '+' '-'
%left '*'
%right '~' '#'
%%
list:
        | list '\n'
        | list asgn '\n'  { code2(popd, STOP); return 1; }
        | list exp '\n'   { code2(print, STOP); return 1; }
        | list cmp '\n'   { code(STOP); return 1; }
        | list error '\n' { yyerrok; }
        ;

asgn:     VAR '=' exp     { $$ = code3(varpush, (Inst)$1, assign); }
        ;

exp:      conjunto            {
                $$ = code2(constpush, (Inst)install("", NUMBER, $1));
            }
        | VAR                 { $$ = code3(varpush, (Inst)$1, eval); }
        | asgn
        | BLTIN '(' exp ')'   { $$ = code2(bltin, (Inst)$1->u.ptr); }
        | exp '+' exp         { $$ = code(add); }
        | exp '*' exp         { $$ = code(mul); }
        | exp '-' exp         { $$ = code(sub); }
        | '~' exp             { $$ = code(negate); }
        | '#' exp             { $$ = code(power); }
        | '(' exp ')'         { $$ = $2; }
        ;

cmp:      exp EQ exp          { code(equal); }
        | exp SUBSET exp      { code(subset); }
        ;

conjunto: '{' '}'             { $$ = creaConjunto(8); }
        | '{' lista '}'       { $$ = $2; }
        ;

lista:    NUMBER              { $$ = creaConjunto(32); insertar($$, $1); }
        | NUMBER AL NUMBER    { $$ = creaConjunto(32); insertarRango($$, $1, $3); }
        | lista ',' NUMBER    { $$ = insertar($1, $3); }
        ;
%%

jmp_buf begin;
char *progname;
int lineno = 1;

int main(int argc, char *argv[]) {
    progname = argv[0];
    init();
    printf("Calculadora de conjuntos (practica 4)\n");
    printf("  maquina virtual de pila (HOC4)\n");
    printf("  + union   * interseccion   - diferencia\n");
    printf("  ~ complemento   # conjunto potencia\n");
    printf("  == iguales   <= subconjunto\n");
    printf("  nombre = {1, 2, 3}   guarda un conjunto\n");
    printf("  potencia(A)          builtin\n");
    printf("  {1 al 20}            rango\n\n");
    setjmp(begin);
    for (initcode(); yyparse(); initcode())
        execute(prog);
    return 0;
}

void execerror(char *s, char *t) {
    warning(s, t);
    longjmp(begin, 0);
}

int yylex(void) {
    int c;
    int d;

    while ((c = getchar()) == ' ' || c == '\t')
        ;

    if (c == EOF)
        return 0;

    if (isdigit(c)) {
        ungetc(c, stdin);
        scanf("%d", &yylval.num);
        return NUMBER;
    }

    if (c == '=') {
        d = getchar();
        if (d == '=')
            return EQ;
        if (d != EOF)
            ungetc(d, stdin);
        return '=';
    }

    if (c == '<') {
        d = getchar();
        if (d == '=')
            return SUBSET;
        if (d != EOF)
            ungetc(d, stdin);
        return c;
    }

    if (isalpha(c)) {
        Symbol *s;
        char sbuf[100];
        char *p = sbuf;

        do {
            if (p < sbuf + 99)
                *p++ = c;
        } while ((c = getchar()) != EOF && isalnum(c));
        if (c != EOF)
            ungetc(c, stdin);
        *p = '\0';
        if (strcmp(sbuf, "al") == 0)
            return AL;
        if ((s = lookup(sbuf)) == (Symbol *)0)
            s = install(sbuf, INDEF, 0);
        yylval.sym = s;
        if (s->type == INDEF)
            return VAR;
        return s->type;
    }

    if (c == '\n')
        lineno++;

    return c;
}

void yyerror(char *s) {
    warning(s, (char *)0);
}

void warning(char *s, char *t) {
    fprintf(stderr, "%s: %s", progname, s);
    if (t)
        fprintf(stderr, " %s", t);
    fprintf(stderr, " cerca de la linea %d\n", lineno);
}
