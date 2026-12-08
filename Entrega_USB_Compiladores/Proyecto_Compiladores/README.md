# MiniSQL — un CRUD con yacc y máquina de pila

Intérprete de un subconjunto de SQL (crear, leer, actualizar y eliminar) construido
con la misma arquitectura que **hoc6** del curso:

> gramática (yacc) → **genera código** para una **máquina de pila** → se **ejecuta**

La versión de entrega parte de la revisión `ed15377` de [AbsorbedSun/MiniSQL_Compiladores](https://github.com/AbsorbedSun/MiniSQL_Compiladores/tree/ed15377).

## 1. Archivos (y su equivalente en hoc)

| Archivo    | Equivale a        | Qué contiene |
|------------|-------------------|--------------|
| `sql.y`    | `hoc6.y`          | Gramática, acciones que generan código, `yylex` a mano, manejo de errores y `main` |
| `sql.h`    | `hoc.h`           | `Symbol`, `Datum`, `Inst`, estructuras `Tabla`/`Fila`, prototipos de instrucciones |
| `code.c`   | `code.c`          | Pila, `code()`, `execute()`, operadores y las instrucciones de cada sentencia SQL |
| `storage.c` | — | Escribe una tabla por archivo `.tbl`, confirma los cambios y bloquea el almacén mientras se usa |
| `symbol.c` | `symbol.c`        | Tabla de símbolos (lista ligada): `lookup`, `install`, `emalloc` |
| `init.c`   | `init.c`          | Instala las palabras clave (`select`, `from`, …) en la tabla de símbolos |
| `Makefile` | `Makefile`        | Genera el analizador con `byacc` o `bison -y` y compila con C11 |
| `demo_minisql.sql` | —         | Demostración original sobre la tabla `alumnos` |
| `pruebas/` | —                | Esquema, 40 registros, prueba CRUD, resultados y verificador |

## 2. Compilar y ejecutar

Desde la raíz del proyecto usa GNU Make, un compilador de C11 y Berkeley Yacc
(`byacc`) o GNU Bison. El analizador léxico está escrito en C. La base se guarda
en memoria durante la ejecución y en `datos/<tabla>.tbl` después de cada cambio. Para `make test` se requiere Python 3.8 o
posterior con el módulo estándar `sqlite3`.

```
make
make demo
make test
make test-sanitize
./minisql --memoria demo_minisql.sql
./minisql
./minisql --memoria -t demo_minisql.sql
make clean
```

`make demo` ejecuta `pruebas/esquema.sql`, `pruebas/datos.sql` y `pruebas/crud.sql`
en el mismo proceso. Cada tabla (`Perro`, `Pelicula`, `Articulo` y `Libro`)
empieza con diez filas. La secuencia modifica una fila por tabla, borra otra y
la reinserta para recuperar el conteo inicial. La salida completa está en
[`pruebas/resultados_crud.txt`](pruebas/resultados_crud.txt).

`make test` compara las veinte consultas de la demostración con SQLite en
memoria y revisa también el esquema, la recuperación ante errores y el ciclo
`SAVE` / `LOAD`. `make test-sanitize` requiere un compilador con AddressSanitizer
y UndefinedBehaviorSanitizer. Para elegir Bison, ejecuta `make clean` y
`make YACC_CMD='bison -y'`.

El [Manual técnico](Manual_Tecnico_MiniSQL.docx) contiene la gramática completa
y el diagrama. El [Manual de usuario](Manual_Usuario_MiniSQL.docx) explica la
ejecución e incluye cuatro capturas de las pruebas.

## Almacenamiento y preparación de la revisión

`./minisql` carga automáticamente `datos/perro.tbl`, `datos/pelicula.tbl`,
`datos/articulo.tbl` y `datos/libro.tbl`. Cada archivo contiene una tabla,
su esquema y sus filas, escritos como texto SQL. Se actualiza al ejecutar
`CREATE`, `INSERT`, `UPDATE` y `DELETE`. `DROP TABLE` elimina el archivo.
Al volver a abrir MiniSQL se recupera el último estado confirmado.

El motor escribe un temporal y lo sustituye con `rename`. Una falla de escritura
se informa y conserva el estado anterior. Un bloqueo impide dos intérpretes
escribiendo en la misma carpeta. `--datos carpeta` elige otro almacén y
`--memoria` ejecuta una sesión temporal. `SAVE` y `LOAD` conservan su función de
exportación e importación de SQL.

```sh
make preparar
./minisql --datos .build/revision
```

`make preparar` reconstruye los dos almacenes de ensayo dentro de `.build`.
`.build/revision` comienza con las cuatro tablas y diez filas por tabla.
`.build/libro` comienza vacío para demostrar `CREATE TABLE Libro` y su CRUD.
Cierra las sesiones de ensayo antes de prepararlos otra vez.
La [guía de defensa](GUIA_DEFENSA.md) contiene el recorrido y las respuestas.
Los manuales actualizados describen los archivos `.tbl`.

## 3. Lenguaje soportado

Las sentencias terminan en `;`. Palabras clave sin distinguir mayúsculas. Comentarios con `--`.
Textos entre comillas simples (`'it''s'`). Tipos: `INT`, `FLOAT`, `TEXT`.

```
CREATE TABLE t (col tipo, ...);
DROP TABLE t;
INSERT INTO t VALUES (v1, v2, ...);
INSERT INTO t (c1, c2) VALUES (v1, v2);        -- las demás columnas quedan en NULL
SELECT * | c1, c2 | COUNT(*) FROM t [WHERE cond] [ORDER BY col [ASC|DESC]];
UPDATE t SET c1 = expr [, c2 = expr ...] [WHERE cond];
DELETE FROM t [WHERE cond];
SHOW TABLES;    DESCRIBE t;    TRACE ON;  TRACE OFF;
SAVE 'archivo.sql';     LOAD 'archivo.sql';    -- guardar / recuperar la base
```

`SAVE` escribe la base como un **script SQL** (`CREATE TABLE` + un `INSERT` por fila) y `LOAD`
lo ejecuta con el propio intérprete. Un error detiene la carga y los cambios previos siguen
disponibles. Las rutas relativas se resuelven desde el directorio de trabajo.

Expresiones (en `WHERE`, `SET` y `VALUES`): números, textos, `NULL`, columnas, `+ - * /`,
`= <> != < <= > >=`, `AND OR NOT`, `IS NULL`, `IS NOT NULL` y paréntesis.
Los números aceptan notación decimal y científica, como `1.25e-7`.
Precedencia de menor a mayor: `OR`, `AND`, `NOT`, comparaciones, `+ -`, `* /`, `-` unario.

### Gramática (resumen)

```
list    : /* nada */ | list ';' | list stmt ';' | list error ';'
stmt    : create | drop | insert | select | update | delete | show | describe | trace
        | SAVE STRING | LOAD STRING
create  : CREATE TABLE ident '(' coldefs ')'          coldef : ident tipo
insert  : INSERT INTO ident VALUES '(' exprlist ')'
        | INSERT INTO ident '(' idlist ')' VALUES '(' exprlist ')'
select  : SELECT selcols FROM ident where_opt order_opt
selcols : '*' | COUNT '(' '*' ')' | collist
order_opt : /* nada */ | ORDER BY ident dir           dir : /* nada */ | ASC | DESC
update  : UPDATE ident SET asiglist where_opt         asig   : ident '=' expr
delete  : DELETE FROM ident where_opt
where_opt : /* nada */ | WHERE expr
expr    : NUMBER | STRING | NULO | ident | '(' expr ')' | expr op expr | '-' expr
        | NOT expr | expr IS NULO | expr IS NOT NULO
```

## 4. Cómo funciona una sentencia

```
 texto SQL ──► yylex (tokens) ──► yyparse (gramática) ──► code(): llena prog[]
                                                              │  al llegar a ';'
                                                              ▼
                                 execute(prog): la máquina de pila corre el código
```

1. `yylex` convierte el texto en tokens. Las palabras clave están en la tabla de símbolos
   (`init.c`); un nombre que no existe se instala como `UNDEF` y se devuelve como `IDENT`;
   si ya es una tabla se devuelve `TABNAME`.
2. `yyparse` reconoce **una** sentencia. Cada regla emite instrucciones con `code()`.
3. Al reducir `list stmt ';'` se emite `STOP` y se acepta la sentencia. `run()` llama a `execute(prog)`.
4. Ante un error de sintaxis, `list error ';'` devuelve el control al ciclo. Un error de ejecución
   vuelve con `longjmp`. El ciclo principal continúa y al terminar devuelve estado 1 si hubo
   algún diagnóstico. Durante una carga se detiene el archivo al primer error.

### La tabla de símbolos es el catálogo

Cuando se ejecuta `CREATE TABLE alumnos ...`, el símbolo `alumnos` cambia de tipo
`UNDEF` a `TABNAME` y su campo `u.tabla` apunta a la tabla en memoria. `DROP TABLE` lo
regresa a `UNDEF`. Así `SHOW TABLES` solo recorre la lista de símbolos.

## 5. La máquina de pila

Cada instrucción es un apuntador a función (`Inst`), igual que en hoc. Los **operandos en línea**
(símbolos, enteros, direcciones de código) ocupan celdas de `prog[]` justo después de la
instrucción, y la propia instrucción los lee con `*pc++`.

**Operandos y operadores** (trabajan con la pila): `constpush`, `nullpush`, `namepush`,
`typepush`, `colpush` (valor de una columna de la fila actual), `add sub mul div negate`,
`gt ge lt le eq ne`, `and or not`, `isnull isnotnull`.

**Sentencias**: `create`, `drop`, `insert`, `select`, `update`, `delete`, `setcols`,
`showtables`, `describe`, `settrace`, `save`, `load`.

### Idea central: WHERE se compila a código y se ejecuta por fila

Igual que `while` en hoc reserva una cabecera con huecos (`whilecode, STOP, STOP`) y los
rellena cuando ya conoce el cuerpo, aquí `SELECT` reserva su cabecera, deja que la gramática
genere el código de la condición y después completa los huecos:

```
select:  h[0]=selectcode  h[1]=cond  h[2]=fin  h[3]=tabla  h[4]=ncols
         h[5]=columna del ORDER BY (0 si no hay)  h[6]=1 si es DESC
update:  h[0]=updatecode  h[1]=cuerpo h[2]=cond h[3]=fin   h[4]=tabla
delete:  h[0]=deletecode  h[1]=cond  h[2]=fin  h[3]=tabla
```

`selectcode` recorre las filas; para cada una fija la fila actual y llama
`execute(cond)`; el resultado (0/1) queda en la pila y decide si la fila se incluye.

### Ejemplo real  (`./minisql -t`)

`SELECT nom FROM p WHERE id > 1 AND nom = 'Luis';`

```
--- codigo generado ---
0000  namepush   nom              mete el nombre de la columna pedida
0002  select     @0007 @0019 p 1  cond en 7, fin en 19, tabla p, 1 columna
0007  colpush    id               ┐
0009  constpush  1                │
0011  gt                          │ código de la condición
0012  colpush    nom              │ (se ejecuta una vez por fila)
0014  constpush  'Luis'           │
0016  eq                          │
0017  and                         ┘
0018  STOP                        fin de la condición
0019  STOP                        fin del programa
```

La traza de la segunda fila (`Luis`) muestra la pila evolucionando:

```
colpush    pila=[]            →  gt   pila=[2, 1]   →  1
colpush    pila=[1]           →  eq   pila=[1, 'Luis', 'Luis']  →  1
and        pila=[1, 1]        →  resultado 1: la fila entra al SELECT
```

### ORDER BY, COUNT(*) y LOAD

- **ORDER BY**: `selectcode` marca las filas que pasan el `WHERE`, reúne sus apuntadores y los
  ordena con `qsort` antes de imprimir. `NULL` va primero en `ASC` y los empates conservan el orden de
  inserción (campo `Fila.seq`).
- **COUNT(*)**: la gramática pasa `ncols = -1` en la cabecera; `selectcode` cuenta las filas que
  cumplen el `WHERE` e imprime una sola celda.
- **LOAD** no ejecuta el archivo dentro de la propia instrucción: solo anota el nombre en
  `cargar_pendiente`. Cuando `execute` termina, `run()` (en `sql.y`) llama a `incluir()`, que
  cambia la entrada al archivo y vuelve a ejecutar `run()` con su propio contexto de
  recuperación. Al terminar restaura el archivo y la línea anteriores. Durante la carga se
  apagan los mensajes de estado de las operaciones sobre filas y tablas.

## 6. Decisiones de diseño

- **Valores con etiqueta** (`Datum`: `V_NULL`, `V_NUM`, `V_STR`) porque, a diferencia de hoc,
  hay dos tipos de dato. Los números se guardan como `double`; `INT` valida que sea entero.
- **UPDATE y DELETE revisan antes de modificar**. Evalúan el filtro de todas las filas y `UPDATE`
  valida sus nuevas asignaciones antes de aplicarlas. La prueba de división entre cero
  comprueba que los valores originales se conservan ante ese error.
- **UPDATE evalúa todos los lados derechos antes de asignar**, por lo que
  `SET a = b, b = a` intercambia los valores correctamente.
- **NULL**: cualquier comparación con NULL es falsa; la aritmética con NULL da NULL.
- **Errores en español** con número de línea; el análisis continúa con la sentencia siguiente.
- Identificadores en minúsculas internamente (`Alumnos` = `alumnos`).

## 7. Límites y posibles ampliaciones

No incluye: `JOIN`, `GROUP BY`, otras funciones de agregado (`SUM`, `AVG`…), expresiones en la
lista del `SELECT`, `ORDER BY` de varias columnas, `LIKE` ni llaves primarias. Los datos se conservan automáticamente en archivos `.tbl`. `count`, `order`, `by`, `asc`, `desc`, `save` y
`load` son palabras reservadas (no sirven como nombre de tabla o columna).
Ampliaciones naturales, de menor a mayor esfuerzo: `SUM`/`AVG`/`MIN`/`MAX` (igual que `COUNT`),
`LIKE`, `ORDER BY` con varias columnas, y llaves primarias (validar duplicados en `insertcode`).
