%{
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <setjmp.h>
#include "hoc.h"

#define code2(c1, c2)     code(c1); code(c2)
#define code3(c1, c2, c3) code(c1); code(c2); code(c3)

void yyerror(char *s);
int yylex(void);
int yyparse(void);
int follow(int expect, int ifyes, int ifno);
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
%token PRINT WHILE IF ELSE AL
%token OR AND GT GE LT LE EQ NE NOT
%type <conj> conjunto lista_conjunto
%type <inst> stmt asgn exp condexp stmtlist cond while if end

/* Conflictos esperados: else mas cercano y {} como conjunto o bloque. */
%expect 2

%right '='
%left OR
%left AND
%nonassoc GT GE LT LE EQ NE
%left '+' '-'
%left '*'
%right '~' '#' NOT
%%

list:
        | list '\n'
        | list stmt '\n'       { code(STOP); return 1; }
        | list exp '\n'        { code2(print, STOP); return 1; }
        | list condexp '\n'    { code2(printbool, STOP); return 1; }
        | list error '\n'      { yyerrok; }
        ;

stmt:     asgn                { code(popd); $$ = $1; }
        | PRINT exp           { code(print); $$ = $2; }
        | while cond stmt end {
                ($1)[1] = (Inst)$3;
                ($1)[2] = (Inst)$4;
                $$ = $1;
            }
        | if cond stmt end {
                ($1)[1] = (Inst)$3;
                ($1)[3] = (Inst)$4;
                $$ = $1;
            }
        | if cond stmt end ELSE stmt end {
                ($1)[1] = (Inst)$3;
                ($1)[2] = (Inst)$6;
                ($1)[3] = (Inst)$7;
                $$ = $1;
            }
        | '{' stmtlist '}'    { $$ = $2; }
        ;

cond:     '(' condexp ')'     { code(STOP); $$ = $2; }
        ;

while:    WHILE               { $$ = code3(whilecode, STOP, STOP); }
        ;

if:       IF                  { $$ = code(ifcode); code3(STOP, STOP, STOP); }
        ;

end:      /* vacio */         { code(STOP); $$ = progp; }
        ;

stmtlist: /* vacio */         { $$ = progp; }
        | stmtlist '\n'       { $$ = $1; }
        | stmtlist stmt       { $$ = $1; }
        ;

asgn:     VAR '=' exp         { $$ = $3; code3(varpush, (Inst)$1, assign); }
        ;

exp:      conjunto            {
                $$ = code2(constpush, (Inst)install("", NUMBER, $1));
            }
        | VAR                 { $$ = code3(varpush, (Inst)$1, eval); }
        | BLTIN '(' exp ')'   { $$ = $3; code2(bltin, (Inst)$1->u.ptr); }
        | '(' exp ')'         { $$ = $2; }
        | exp '+' exp         { $$ = $1; code(add); }
        | exp '-' exp         { $$ = $1; code(sub); }
        | exp '*' exp         { $$ = $1; code(mul); }
        | '~' exp             { $$ = $2; code(negate); }
        | '#' exp             { $$ = $2; code(power); }
        ;

condexp:  exp GT exp          { $$ = $1; code(gt); }
        | exp GE exp          { $$ = $1; code(ge); }
        | exp LT exp          { $$ = $1; code(lt); }
        | exp LE exp          { $$ = $1; code(le); }
        | exp EQ exp          { $$ = $1; code(eq); }
        | exp NE exp          { $$ = $1; code(ne); }
        | condexp AND condexp { $$ = $1; code(and); }
        | condexp OR condexp  { $$ = $1; code(or); }
        | NOT condexp         { $$ = $2; code(not); }
        | '(' condexp ')'     { $$ = $2; }
        ;

conjunto: '{' '}'             { $$ = creaConjunto(8); }
        | '{' lista_conjunto '}' { $$ = $2; }
        ;

lista_conjunto:
          NUMBER              { $$ = creaConjunto(32); insertar($$, $1); }
        | NUMBER AL NUMBER    { $$ = creaConjunto(32); insertarRango($$, $1, $3); }
        | lista_conjunto ',' NUMBER { $$ = insertar($1, $3); }
        ;
%%

jmp_buf begin;
char *progname;
int lineno = 1;

int main(int argc, char **argv) {
    (void)argc;
    progname = argv[0];
    init();
    printf("Calculadora de conjuntos (practica 5)\n");
    printf("  if, else y while con comparaciones de conjuntos\n");
    printf("  < subconjunto propio   <= subconjunto\n");
    printf("  > superconjunto propio >= superconjunto\n");
    printf("  == iguales             != diferentes\n");
    printf("  && y logico   || o logico   ! negacion\n\n");

    setjmp(begin);
    for (initcode(); yyparse(); initcode())
        execute(prog);
    return 0;
}

int yylex(void) {
    int c;

    while ((c = getchar()) == ' ' || c == '\t')
        ;

    if (c == EOF)
        return 0;

    if (isdigit(c)) {
        ungetc(c, stdin);
        scanf("%d", &yylval.num);
        return NUMBER;
    }

    if (isalpha(c)) {
        Symbol *s;
        char sbuf[100];
        char *p = sbuf;

        do {
            if (p >= sbuf + sizeof(sbuf) - 1) {
                *p = '\0';
                execerror("nombre demasiado largo", sbuf);
            }
            *p++ = c;
        } while ((c = getchar()) != EOF && isalnum(c));
        if (c != EOF)
            ungetc(c, stdin);
        *p = '\0';

        s = lookup(sbuf);
        if (s == 0)
            s = install(sbuf, INDEF, 0);
        yylval.sym = s;
        return s->type == INDEF ? VAR : s->type;
    }

    switch (c) {
    case '>': return follow('=', GE, GT);
    case '<': return follow('=', LE, LT);
    case '=': return follow('=', EQ, '=');
    case '!': return follow('=', NE, NOT);
    case '|': return follow('|', OR, '|');
    case '&': return follow('&', AND, '&');
    case '\n': lineno++; return '\n';
    default: return c;
    }
}

int follow(int expect, int ifyes, int ifno) {
    int c = getchar();
    if (c == expect)
        return ifyes;
    if (c != EOF)
        ungetc(c, stdin);
    return ifno;
}

void yyerror(char *s) {
    warning(s, (char *)0);
}

void execerror(char *s, char *t) {
    warning(s, t);
    longjmp(begin, 0);
}

void warning(char *s, char *t) {
    fprintf(stderr, "%s: %s", progname, s);
    if (t)
        fprintf(stderr, " %s", t);
    fprintf(stderr, " cerca de la linea %d\n", lineno);
}
