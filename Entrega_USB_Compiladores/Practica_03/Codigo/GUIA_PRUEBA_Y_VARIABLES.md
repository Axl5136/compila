# Práctica 3: prueba de los tres conjuntos y explicación de las variables

## Ejecutar la prueba

Ejecuta desde la carpeta `Codigo` de la práctica 3.

```sh
make
./conj < pruebas/tres_variables.in
```

Para escribir los ejemplos tú mismo, ejecuta `./conj` y pega el contenido de
`pruebas/tres_variables.in`. Cada instrucción termina con Enter. Puedes salir
con Ctrl+D.

Las variables `primero`, `segundo` y `tercero` tienen siete letras cada una:

```text
primero = {1 al 20}
segundo = {10 al 30}
tercero = {1 al 5}
```

Los extremos están incluidos. Para ver el valor guardado, escribe el nombre
solo. La asignación por sí misma no imprime el conjunto.

## Operaciones y resultados

La prueba usa `+` para unión, `*` para intersección, `<=` para subconjunto
o igual y `==` para igualdad. `=` sirve para asignar.

En las siguientes explicaciones, «del 1 al 30» abrevia el conjunto de todos
los enteros desde 1 hasta 30, incluidos ambos extremos; el programa imprime
todos los elementos.

- `primero + segundo`: del 1 al 30.
- `primero + tercero`: del 1 al 20, porque `tercero` ya está incluido en `primero`.
- `segundo + tercero`: del 10 al 30 y del 1 al 5; faltan 6, 7, 8 y 9.
  El programa imprime primero 10 a 30 y después 1 a 5. Un conjunto no necesita
  estar ordenado.
- `primero * segundo`: del 10 al 20, los elementos que tienen en común.
- `primero * tercero`: del 1 al 5.
- `segundo * tercero`: `{}`, porque no tienen elementos en común.
- `tercero <= primero`: `si`.
- Las otras cinco comparaciones de subconjunto entre variables distintas:
  `no`. Por ejemplo, `primero <= segundo` es falso porque 1 no está en `segundo`.
- Las tres comparaciones de igualdad entre variables distintas: `no`.
- Cada variable comparada consigo misma mediante `==`: `si`.

`<=` acepta también conjuntos iguales: significa subconjunto o igual, no
subconjunto propio o estricto. Si el símbolo del pizarrón exige subconjunto
estricto, este operador por sí solo no lo distingue.

## Qué hace cada archivo

- `conjunto.y`: contiene la gramática y la función `yylex`.
- `symbol.c`: implementa `lookup`, `install` y la cabeza `symlist` de la lista.
- `hoc.h`: define `Symbol`, la estructura de cada entrada de la tabla.
- `init.c`: registra la función incorporada `potencia` antes de leer la entrada.
- `conjunto.c`: realiza las operaciones matemáticas sobre los conjuntos.

## La explicación fácil

Piensa en la tabla de símbolos como un registro de nombres. Cada entrada
guarda el nombre, su tipo, un puntero a su valor y un enlace a la siguiente
entrada.

1. `yylex` lee el texto carácter por carácter y reconoce números, nombres y
   operadores. Al leer `primero`, junta sus letras en `sbuf`.
2. `sbuf` es un arreglo temporal de caracteres. Contiene el texto `"primero"`;
   no contiene el conjunto `{1 al 20}`. En este código se llama `sbuf`, no `buff`.
3. `lookup(sbuf)` recorre la lista y compara los nombres con `strcmp`. Si
   encuentra el nombre, devuelve un puntero a su entrada. Si no, devuelve `0`,
   que aquí representa un puntero nulo (`NULL`).
4. Solo si no existe, `install(sbuf, INDEF, 0)` crea una entrada. Copia el
   nombre en memoria propia, la marca como indefinida y la agrega al inicio
   de la lista.
5. `yylval.sym = s` entrega al analizador sintáctico el puntero a esa entrada.
   `yylex` devuelve el token `VAR` incluso si la entrada sigue marcada `INDEF`,
   para que la gramática pueda reconocer una asignación a una variable nueva.
6. Cuando la gramática reconoce `primero = {1 al 20}`, guarda el puntero al
   conjunto en `u.val` y cambia el tipo de la entrada a `VAR`.
7. La próxima vez que aparece `primero`, `lookup` encuentra la misma entrada.
   No vuelve a instalarla. Si la expresión necesita su valor, la gramática
   obtiene el conjunto desde `u.val`.

Registrar un nombre y asignarle un conjunto son pasos distintos. Si escribes
un nombre nuevo sin asignación, se registra como `INDEF`, pero al intentar
evaluarlo aparece el error `variable no definida`.

## Las líneas clave

En `conjunto.y`, dentro de `yylex`:

```c
if ((s = lookup(sbuf)) == (Symbol *)0)
    s = install(sbuf, INDEF, 0);
yylval.sym = s;
if (s->type == INDEF)
    return VAR;
return s->type;
```

En palabras: «Busco el nombre y guardo el resultado en `s`. Si no existe,
lo registro como indefinido. Entrego su entrada a la gramática».

En `symbol.c`, `install` inserta al principio con estas dos instrucciones:

```c
sp->next = symlist;
symlist = sp;
```

La primera conecta la entrada nueva con la cabeza anterior. La segunda
convierte la entrada nueva en la cabeza. Tras las tres asignaciones de la
prueba, la lista queda así:

```text
symlist -> tercero -> segundo -> primero -> potencia -> NULL
```

`potencia` ya estaba registrada por `init()`. Agregar al principio no ordena
las variables alfabéticamente: deja primero el nombre instalado más reciente.

La asignación del conjunto ocurre en otra parte de `conjunto.y`, en la regla
`asgn`:

```c
$$ = $1->u.val = $3;
$1->type = VAR;
```

`$1` es la entrada de la variable, `$3` es el conjunto de la derecha y `$$`
es el valor de la regla. Se guarda el conjunto en la entrada y se marca como
variable definida.

## Para decirlo en clase

> `yylex` lee el nombre y lo guarda temporalmente en `sbuf`. Después llama a
> `lookup` para buscarlo en la tabla de símbolos. Si ya existe, reutiliza su
> entrada; si no existe, recibe `NULL` y llama a `install` para registrarlo
> como indefinido al inicio de la lista. Finalmente, la regla de asignación
> guarda el conjunto en esa entrada y lo marca como variable definida.

Dos ceros que no debes confundir: `strcmp(a, b) == 0` significa que los textos
son iguales; `lookup(nombre) == NULL` significa que no se encontró una entrada.
