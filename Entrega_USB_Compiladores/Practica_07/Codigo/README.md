# Práctica 7 — Funciones y procedimientos con números grandes

Extiende la calculadora de la práctica 6 con funciones, procedimientos,
argumentos por valor y recursión, siguiendo HOC6 de Kernighan y Pike. Conserva
la aritmética de enteros grandes, las decisiones `if/else` y los ciclos `while`
y `for` de las prácticas anteriores.

El enunciado local `compipracticas_codigo1/prac7compila.docx` permite sustituir
«complejos» por el tipo elegido previamente; en este proyecto ese tipo es
`Grande`. También pide escribir y llamar una función de potencia: está en
`prueba_potencia.txt`, implementada con multiplicaciones y un ciclo `for`.

## Compilar y ejecutar

Requiere un compilador C y `byacc` o Bison. Para las pruebas automáticas se
necesita Python 3. En esta Mac se utiliza el `byacc` ya instalado; el Makefile
lo prefiere para evitar la dependencia de Xcode completo de `/usr/bin/yacc`.

Ejecuta desde la carpeta `Codigo` de la práctica 7.

```sh
make
./calc
```

Escribir una expresión seguida de Enter imprime su resultado. Las asignaciones
no imprimen; `print expr` imprime explícitamente. Para salir, `Ctrl+D`.

```sh
./calc < prueba_funciones.txt
./calc < prueba_potencia.txt
./calc < prueba_funciones_errores.txt
./calc archivo1.txt archivo2.txt
./calc archivo1.txt -                 # después lee la entrada estándar
```

Se puede elegir otro generador o compilador:

```sh
make clean
make YACC_CMD="bison -y" CC=cc
```

`y.tab.c`, `y.tab.h` y `calc` se generan al compilar. Los cambios al analizador
se hacen en `hoc7.y`.

## Ejemplo de la función solicitada

La consigna adicional del audio pide un factorial recursivo y una función de
potencia para calcular **70!** y el **gúgol (10^100)**. Ambas están definidas
en `entrada.txt` con el lenguaje de la calculadora, usando multiplicaciones
y llamadas recursivas. Para ejecutar exactamente lo solicitado:

```sh
make
./calc < entrada.txt
```

La salida muestra 70!, una línea en blanco y el gúgol, un 1 seguido de
100 ceros. `print()` agrega esa línea de separación. Los resultados completos
están en `esperados/entrada.txt`. Las
funciones reciben enteros no negativos como argumento del factorial o como
exponente; `$1` es el número/base y `$2` es el exponente. El texto normalizado
de la consigna proporcionada en el chat está en `transcripcion_audio.txt`.

`prueba_potencia.txt` conserva además el ejemplo con un ciclo `for`:

```text
func potencia() {
    r = 1
    for (i = 1; i <= $2; i = i + 1) r = r * $1
    return r
}
potencia(2, 100)
potencia(2, 100) == 2^100
```

Produce `1267650600228229401496703205376` y `1`. El segundo argumento de esta
función debe ser un entero no negativo. El archivo de prueba también incluye
versiones con `while`, recursión y exponenciación rápida, además de un
procedimiento que muestra las potencias de 10 desde el exponente 0 al 12.

## Lenguaje agregado

| Construcción | Uso |
| --- | --- |
| `func nombre() cuerpo` | Define una función; debe ejecutar `return expr`. |
| `proc nombre() cuerpo` | Define un procedimiento; termina al acabar su cuerpo o con `return`. |
| `nombre(e1, e2, ...)` | Llama a una función en una expresión, o a un procedimiento como sentencia. |
| `$1`, `$2`, … | Lee un argumento dentro de una definición. |
| `$n = expr` | Modifica la copia local del argumento. |
| `return expr` | Devuelve un valor y abandona la función, incluso dentro de ciclos. |
| `return` | Abandona un procedimiento sin devolver valor. |

La declaración usa paréntesis vacíos: los argumentos se nombran con `$n` dentro
del cuerpo. Una definición debe aparecer antes de su uso, salvo la llamada
recursiva a sí misma. El cuerpo empieza en la misma línea que `)`; si es un
bloque, `{` debe ir en esa línea. El `else` va junto a la sentencia anterior o
en la misma línea que su `}`.

Los argumentos son por valor. Cambiar `$1` no modifica la variable usada en la
llamada. Las demás variables son globales; en una función recursiva se deben
conservar los valores propios de cada llamada en sus argumentos. Las
comparaciones llegan como 1 o 0 y también pueden devolverse como resultados.

## Implementación

| Archivo | Cambio principal |
| --- | --- |
| `hoc7.y` | Agrega `narg` a `%union`, tokens, definiciones, llamadas, retornos y `$n`; adapta el lexer y la lectura de varios archivos. |
| `hoc.h` | Agrega `Symbol.u.defn`, mueve `Inst` antes de `Symbol` y declara las instrucciones de funciones. |
| `code.c` | Implementa `call`, `arg`, `argassign`, `funcret`, `procret` y los marcos de llamada; propaga `return` por `if`, `while` y `for`. |
| `init.c` | Registra `func`, `proc` y `return`. |
| `math.c`, `symbol.c` | Conservan las operaciones de `Grande` y la tabla de símbolos de la práctica 6. |

Una llamada genera el código de cada argumento y después
`call | símbolo | cantidad | tipo esperado`. El último campo detecta cambios
entre `func` y `proc` después de compilar la llamada. El marco guarda el primer argumento, la cantidad
de argumentos y la dirección de retorno. `arg` copia el valor; `argassign`
libera la copia anterior del argumento antes de reemplazarla. Al retornar se
liberan los argumentos con `drop`; una función deja su resultado en la pila.

Las definiciones permanecen al principio de `prog[]`. `define` guarda el inicio
en el símbolo y avanza `progbase`; `initcode` reutiliza solamente el espacio de
la sentencia actual. Una redefinición actualiza el símbolo para llamadas futuras.

## Revisión del código de referencia

La base proviene de la [Práctica 07 de AbsorbedSun/Compiladores](https://github.com/AbsorbedSun/Compiladores/tree/main/PracticasAGA/Practica07).
Se cotejó con el enunciado local y con la práctica 6 de este proyecto. Además
de adaptar el Makefile, se corrigieron estos casos:

- Una definición inválida conserva la variable, función o procedimiento previo.
  El valor anterior de una variable se libera solo cuando la nueva definición
  termina correctamente. Se confirma al reconocer el salto de línea final,
  para que Bison y byacc recuperen los errores de la misma manera.
- Si una función compilada lee una variable que luego se redefine como función,
  informa el cambio de tipo antes de acceder a su valor.
- Una llamada compilada detecta si su destino cambió entre función y
  procedimiento; así se evita dejar valores extra o consumir datos de otra
  llamada en la pila.
- Las llamadas sin argumentos guardan una dirección válida dentro de la pila.
- El lexer reinicia sus contadores al cambiar de archivo. Si un archivo no se
  puede abrir, se continúa con los siguientes y el proceso termina con código 1.
- Los errores durante la generación de código también deshacen una definición
  en curso; un cuerpo incompleto al final de archivo no se ejecuta.
- Los predefinidos guardan su símbolo como operando, evitando conversiones entre
  apuntadores de funciones con firmas incompatibles.

## Validación reproducible

```sh
make test
make test-sanitize
```

Las 22 pruebas de integración cubren la entrada del audio, sus casos base,
las llamadas anidadas y las funciones y potencias de ejemplo,
factorial recursivo de 300, argumentos por valor, retornos en ciclos anidados,
redefiniciones, errores de argumentos, límites de pila, recuperación después de
errores, varios archivos y definiciones incompletas. Los resultados numéricos
se contrastan con enteros exactos y `math.factorial` de Python.

Nueve archivos de las prácticas 4, 5 y 6 se comparan con las salidas y
diagnósticos de una compilación aislada de la práctica 6, conservados en
`esperados/`. Se verifica también que el `for` siga imprimiendo exactamente los
400 múltiplos de 10000000 hasta 4000000000.

La suite pasó en esta Mac con `byacc` y Bison 2.3, en compilación normal y con
AddressSanitizer y UndefinedBehaviorSanitizer. Los archivos de errores producen
diagnósticos intencionales; las entradas válidas no producen diagnósticos.

## Límites heredados de HOC

- La máquina reserva 2000 casillas de programa, 1024 datos y 1000 marcos de
  llamada; informa si se agota alguno de estos espacios.
- La división es entera y trunca hacia cero. El operador `^` requiere un
  exponente no negativo que quepa en `unsigned long`.
- No hay variables locales nombradas, `break`, `continue`, cadenas ni `read`.
- Yacc avisa de 14 conflictos shift/reduce: los 5 heredados de las prácticas
  anteriores y 9 asociados a `return`/`return expr`. Se resuelven con shift,
  como en HOC; el `else` se une al `if` más cercano.
- Como intérprete HOC, recupera los errores del lenguaje y continúa con la
  siguiente línea; esos diagnósticos no cambian el código de salida del proceso.

Para eliminar los archivos generados:

```sh
make clean
```
