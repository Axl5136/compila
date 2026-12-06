# Practica 06 - Ciclo for en la calculadora de numeros grandes

## Compilar y probar
    make
    ./calc < prueba_for_mapa.txt
    ./calc < prueba_for_basica.txt
    ./calc < prueba_for.txt
    ./calc < prueba_for_completa.txt
    ./calc < prueba_for_errores.txt
    ./calc < prueba_if.txt
    ./calc < prueba_while.txt
    ./calc < prueba_errores.txt
    ./calc < pruebas.txt          # regresion de la Practica 4 (misma salida)
    make clean

Requiere byacc o bison -y, y gcc. La prueba principal imprime exactamente
400 valores, de 10000000 en 10000000, hasta 4000000000. Su salida es igual
a la de `prueba_while.txt`.

## Que se realizo
Se partio de la Practica 5 con numeros grandes y se agrego un ciclo `for` similar al de C:

    for (inicio; condicion; incremento) sentencia

La implementacion conserva `if`, `else` y `while`. La condicion del `for` termina en un
`dval`, igual que las condiciones de la Practica 5.

El esquema de cinco apuntadores y las tres partes opcionales siguen la
[Practica06 de AbsorbedSun/Compiladores](https://github.com/AbsorbedSun/Compiladores/tree/main/PracticasAGA/Practica06),
que corresponde al mapa aprobado. Las pruebas completas y de errores del for
provienen de esa misma carpeta.

- hoc.h:    declara `forcode()` y conserva `double dval` de la Practica 5.
- code.c:   forcode() ejecuta inicio una vez y luego condicion, cuerpo e incremento.
            Sigue el patron de whilecode(): evalua la condicion antes de entrar a
            while (d.dval) y vuelve a evaluarla despues del cuerpo y del incremento.
            gt(), lt(), eq(), ge(), le(), ne() comparan Grande y dejan 1.0/0.0 en dval.
            ifcode() y whilecode() leen la condicion en dval. and_(), or_(), not_(), tobool(),
            prexpr(). drop() (pop1 de hoc5) libera el Grande si lo es.
            popk()/popg()/popbool(): sacan el tope sabiendo si es Grande o dval (esval[]).
- hoc6.y:   agrega el token FOR y las producciones for, forini, forcond y forinc.
            Conserva IF, ELSE, WHILE, PRINT; GT GE LT LE EQ NE AND OR NOT; bloques
            { }, print, comparaciones y logicos; $$ asignado donde lo pide HOC5; yylex()
            tokeniza > >= < <= == != && || ! con follow().
- init.c:   instala las palabras clave if, else, while, for y print (ademas de abs y fact).
- symbol.c: sin cambios.   Makefile: genera el parser a partir de hoc6.y.

## Lenguaje (ademas de lo de la Practica 4)
    for (inicio; condicion; incremento) stmt
    if (cond) stmt            if (cond) stmt else stmt
    while (cond) stmt         { stmt  stmt ... }        print expr
    > >= < <= == !=           && || !
- cond puede ser una comparacion o cualquier expresion: un Grande distinto de 0 es verdadero.
- Las comparaciones devuelven 1 o 0; si se mezclan con aritmetica o se asignan se convierten
  a Grande:  y = x > 3  deja y = 1  y  (x > 3) + 1  vale 2.
- Un bloque lleva '{' al final de la linea del if/while; el else va en la misma linea que
  el '}' o que el stmt anterior:  if (c) {  ...  } else {  ...  }
- print imprime el valor y salta de linea. Una expresion suelta se imprime con tabulador.
- `mapa_memoria_for.txt` muestra los cinco apuntadores, los STOP y las instrucciones
  postfijas del ejemplo `for (i = 1; i <= 3; i = i + 1) print i`, ademas de la pila de datos.
- `mapas/generacion_for.png` y `mapas/ejecucion_for.png` muestran el mapa como diagrama.
- La cabecera guarda inicio, condicion, incremento, cuerpo y siguiente. Al entrar en
  `forcode()`, `savepc = &prog[1]`. Sus destinos son 6, 13, 21, 32 y 37 para el ejemplo.
- Inicio, condicion e incremento pueden omitirse, como en C. Sin condicion, el ciclo
  siempre es verdadero. Esta calculadora no tiene `break` ni `continue`.
- `prueba_for_mapa.txt` imprime 1, 2 y 3 para demostrar el ejemplo de las imagenes.
- `prueba_for.txt` mantiene la serie de 400 valores; su distribucion en memoria es
  igual a la del ejemplo del mapa y solo cambian las constantes.

## Notas
- bison/byacc avisan de 5 conflictos shift/reduce; todos vienen de HOC y se resuelven con
  shift, que es lo deseado: asgn/expr y expr/stmt antes de '\n' (asignar no imprime), else
  colgante (el else se une al if mas cercano) y '-' binario/unario al inicio de una stmt.
- Correcciones respecto al hoc5 entregado: '_' por '-' en la precedencia, y initcode() tras
  un error de sintaxis (sin eso el codigo a medias de un if/while se ejecutaba con la
  linea siguiente y el programa terminaba con violacion de segmento).
