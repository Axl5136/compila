# Practica 5: decisiones y ciclos con conjuntos

Esta version conserva las operaciones de conjuntos de las practicas 3 y 4 y agrega las instrucciones de HOC5.

## Compilar

```sh
make
```

## Operadores de comparacion

- `A < B`: A es subconjunto propio de B.
- `A <= B`: A es subconjunto de B.
- `A > B`: A es superconjunto propio de B.
- `A >= B`: A es superconjunto de B.
- `A == B`: los conjuntos son iguales.
- `A != B`: los conjuntos son diferentes.

Tambien se aceptan `&&`, `||` y `!` para combinar condiciones.

La funcion `incrementa(A)` crea una copia de `A` y agrega el numero que sigue
de acuerdo con su cardinalidad.

## Pruebas

```sh
./conj < pruebas/if_conjuntos.in
./conj < pruebas/while_conjuntos.in
./conj < pruebas/comparaciones_logicas.in
./conj < pruebas/while_incrementa_20.in
```
