# Práctica 1 — Calculadora de conjuntos (Yacc)

Especificación de Yacc para evaluar expresiones con conjuntos.

## Compilar

```bash
make
./conj
```

## Ejemplos

```text
{1,2,3}+{3,4}
{1 al 20}*{1 al 30}
{1 al 20}=={1 al 30}
{1 al 5}<={1 al 20}
```

Símbolos: `+` unión, `*` intersección, `-` diferencia, `~` complemento, `#` potencia, `==` iguales, `<=` subconjunto.

El [reporte de la práctica](../Reporte_Practica_01.pdf) explica la gramática y las corridas.

Para repetir la corrida del reporte, usa `./conj < prueba_reporte.in`.
