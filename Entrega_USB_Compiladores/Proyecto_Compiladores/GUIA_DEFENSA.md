# Guía de ensayo para la revisión de MiniSQL

El recorrido sigue las preguntas que compartiste. Practica las instrucciones y explica el código que realmente ejecuta tu versión. El profesor puede cambiar el orden o pedir otros valores.

## 1. Prepara la revisión

Abre Terminal y ejecuta lo siguiente desde la carpeta del proyecto.

```sh
cd "/Users/axl5136/ESCOM/compiladores/compila/Entrega_USB_Compiladores/Proyecto_Compiladores"
make
make test
make preparar
```

La prueba debe terminar con `Ran 14 tests` y `OK`. `make preparar` deja una base vacía para Libro en `.build/libro` y una base con los 40 registros en `.build/revision`. Cada repetición reinicia esas dos bases de ensayo. Cierra sus sesiones antes de repetirlo.

Hay dos lugares donde escribir. En Terminal ejecutas `make`, `./minisql`, `ls`, `cat` y `sed`. Cuando aparece `sql>`, escribes SQL terminado en `;`. Para salir de MiniSQL pulsa Ctrl+D al inicio de una línea vacía.

Ten abiertos `sql.y`, `code.c`, `sql.h` y `storage.c`. Usa la búsqueda del editor para localizar los nombres que se indican abajo.

## 2. «Crea Libro y haz un CRUD»

En Terminal abre la base vacía del ejercicio.

```sh
./minisql --datos .build/libro
```

En `sql>` escribe una sentencia cada vez.

```sql
CREATE TABLE Libro (titulo TEXT, autor TEXT, editorial TEXT, anio INT);
INSERT INTO Libro VALUES ('Pedro Páramo', 'Juan Rulfo', 'FCE', 1955);
SELECT * FROM Libro;
UPDATE Libro SET editorial = 'Fondo de Cultura Económica' WHERE titulo = 'Pedro Páramo';
SELECT * FROM Libro;
```

Debes ver una tabla creada, una fila insertada, la fila con editorial FCE, una fila actualizada y la misma fila con la editorial completa.

Puedes decir «CREATE define las columnas. INSERT agrega la fila. SELECT la consulta. UPDATE modifica solamente la fila que cumple WHERE».

Antes de borrar, muestra el archivo desde otra Terminal.

```sh
cat .build/libro/libro.tbl
```

Contiene el CREATE y el INSERT con la editorial actualizada. Sal de MiniSQL con Ctrl+D, vuelve a ejecutar `./minisql --datos .build/libro` y consulta `SELECT * FROM Libro;`. La fila debe seguir presente.

Después completa el borrado en `sql>`.

```sql
DELETE FROM Libro WHERE titulo = 'Pedro Páramo';
SELECT COUNT(*) FROM Libro;
DROP TABLE Libro;
SHOW TABLES;
```

El conteo debe ser 0 y al final aparece «No hay tablas». DELETE elimina filas. DROP elimina la tabla y su archivo. La carpeta de ensayo evita modificar los diez libros de la entrega.

Si pregunta por un identificador, di «En este esquema localizo el libro por su título. Las columnas se declaran en CREATE». Los ejemplos de tus compañeros incluyen un id automático, pero en tu entrega se respetan los campos solicitados. Para el año se escribe `anio`.

## 3. «Muéstrame las tablas y usa FROM y WHERE»

Cierra la sesión de Libro y abre la base de las cuatro tablas.

```sh
./minisql --datos .build/revision
```

En `sql>` ejecuta lo siguiente.

```sql
SHOW TABLES;
SELECT * FROM Perro;
SELECT * FROM Pelicula;
SELECT * FROM Articulo;
SELECT * FROM Libro;
SELECT * FROM Perro WHERE edad = 4;
SELECT edad FROM Perro WHERE edad > 4;
SELECT nombre FROM Perro WHERE edad > 4 ORDER BY nombre;
```

SHOW TABLES debe presentar cuatro tablas con diez filas cada una. El filtro `edad = 4` devuelve a Luna. `edad > 4` devuelve cinco filas. La consulta de nombres ordenados presenta Bruno, Kira, Lola, Max y Rocky. Estos resultados corresponden a tus datos de entrega.

Puedes decir «FROM indica de qué tabla se leen las filas. WHERE decide cuáles pasan el filtro. La lista después de SELECT decide qué columnas se muestran. En la última consulta muestro nombre, aunque filtro por edad».

Si pide mayor o igual, cambia el operador a `>=`. Para combinar condiciones puedes usar `AND`, `OR`, `NOT` y paréntesis. Para contar, usa `SELECT COUNT(*) FROM Perro;`.

## 4. «Enséñame la gramática, SELECT, WHERE e INSERT»

Abre `sql.y`. Entre los dos separadores `%%` están las producciones.

Busca `list:` y `stmt:`. Puedes decir «list es el símbolo inicial. Acepta una secuencia de sentencias que terminan en punto y coma. stmt reúne las operaciones del lenguaje».

Busca `select:` y enseña también `selhead:`, `selcols:`, `collist:` y `order_opt:`.

```text
select:  selhead where_opt order_opt
selhead: SELECT selcols FROM ident
selcols: '*' | COUNT '(' '*' ')' | collist
```

Puedes decir «selhead reconoce SELECT, las columnas y FROM con el nombre de tabla. selcols permite todas las columnas, una lista o COUNT. where_opt agrega el filtro y order_opt el ordenamiento. Las acciones entre llaves generan instrucciones para la máquina».

Busca `where_opt:` y luego `expr:`.

```text
where_opt: /* vacio */ | WHERE expr
expr: ident | NUMBER | expr GT expr | expr EQ expr | ...
```

Puedes decir «WHERE es opcional. La condición es una expresión. En edad > 4, edad es un identificador, 4 es NUMBER y > se reconoce como GT. La acción de esa regla emite gt. La dirección de la condición se coloca en la cabecera del SELECT».

Busca `insert:` y muestra sus dos alternativas, `idlist:` y `exprlist:`.

Puedes decir «La primera forma inserta en el orden del esquema. La segunda declara las columnas que recibirán los valores. exprlist reconoce los valores separados por comas y la acción emite insertcode con la tabla y los contadores».

Si pregunta qué significan `$1` y `$$`, di «$1 es el valor semántico del primer símbolo de una producción. $$ es el valor que esa producción entrega. Aquí se usan para pasar símbolos, cantidades y direcciones de código». `%union` declara esos tipos al inicio del archivo.

## 5. «¿Dónde implementas SELECT en C?»

Abre `code.c` y busca `void selectcode(void)`.

Señala en este orden la lectura de los operandos, `obtener_tabla(s)`, la resolución de columnas, `verificar_columnas(cond, t)`, `marcar_filas(cond, t)` y la impresión de los resultados. `qsort` aplica ORDER BY cuando se solicita.

Puedes decir «La gramática genera el código. selectcode lo ejecuta sobre las tablas. Recupera el esquema, resuelve las columnas y marca las filas que cumplen la condición. Después imprime la proyección o el conteo».

Busca `fila_cumple` y muestra `execute(cond)` y `verdad(pop())`.

Puedes decir «Para cada fila, fijo el contexto y ejecuto el código de WHERE. Su resultado queda en la pila. Lo retiro y decido si esa fila entra al resultado. Una condición ausente acepta todas las filas».

Para `edad > 4`, puedes continuar con `colpush`, `gt` y `comparar`. La pila recibe la edad de la fila y el número 4. gt retira los operandos y deja 1 o 0. Una fila aceptada puede mostrar una columna diferente de la usada en el filtro.

Si pide INSERT en C, busca `insertcode`. Valida las columnas y tipos, crea una Fila, copia sus celdas, la enlaza a la Tabla y llama a `guardar_tabla`.

## 6. «¿Dónde se guarda la información? Enséñame los .tbl»

Desde Terminal, dentro del proyecto, ejecuta lo siguiente.

```sh
ls datos/*.tbl
cat datos/perro.tbl
cat datos/libro.tbl
```

Verás `perro.tbl`, `pelicula.tbl`, `articulo.tbl` y `libro.tbl`. Cada archivo de la entrega contiene una cabecera, el esquema y diez INSERT. Puedes abrirlos con un editor de texto.

Puedes decir «Durante la ejecución las tablas y filas están en memoria. Cada cambio válido se guarda automáticamente en un archivo .tbl por tabla. Al abrir el programa se leen los .tbl y se reconstruye el catálogo. Este formato es texto SQL con el esquema y los datos de una tabla».

En `sql.h`, busca `typedef struct Tabla`, `Fila`, `Columna` y `Datum`. Tabla contiene las columnas y los enlaces a las filas. Cada Fila tiene sus celdas y el enlace a la siguiente.

En `storage.c`, busca `escribir_tabla` y `guardar_tabla`. La primera serializa el esquema y las filas. La segunda escribe un temporal, verifica la escritura y sustituye el .tbl con rename. En `sql.y`, `restaurar_almacen` recorre los .tbl y usa el propio analizador para reconstruirlos.

Para comprobar persistencia delante del profesor, crea o actualiza Libro en su base de ensayo, cierra MiniSQL y vuelve a consultar al reabrir. Si ensayas con `--datos .build/libro`, muestra `.build/libro/libro.tbl` para esa prueba. Los archivos de `datos/` corresponden a la base de entrega.

## 7. Preguntas breves para ensayar sin leer

- ¿Qué hace el léxico? yylex convierte caracteres en tokens y reconoce identificadores, números, cadenas, palabras clave y operadores.
- ¿Qué hace el sintáctico? yyparse comprueba las producciones de sql.y. Sus acciones generan instrucciones para la máquina de pila.
- ¿Qué hace la validación semántica? Comprueba que existan tablas y columnas y que los valores sean compatibles con los tipos declarados.
- ¿FROM y WHERE? FROM elige la tabla. WHERE filtra sus filas. La lista después de SELECT elige las columnas de salida.
- ¿Dónde está el filtro? En where_opt y expr dentro de sql.y. Se ejecuta para cada fila mediante fila_cumple en code.c.
- ¿Cómo persiste? guardar_tabla escribe el .tbl de la tabla modificada. restaurar_almacen lo lee al iniciar.
- ¿Qué ocurre con un error? Se informa la línea. La sentencia inválida falla. Una escritura fallida conserva el estado anterior y las pruebas verifican ese caso.
- ¿Qué hace SAVE? Exporta todas las tablas a un respaldo SQL adicional. El guardado habitual de cada tabla ya es automático.

Haz el ensayo completo una vez usando esta guía y otra vez explicándolo con tus propias palabras. Debes poder señalar cada función y relacionarla con una consulta concreta. Las preguntas provienen de los mensajes que recibiste y el profesor puede pedir variaciones.
