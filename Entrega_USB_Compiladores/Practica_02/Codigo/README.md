# Práctica 2. Modo gráfico con Java

Desde esta carpeta, ejecuta `make run`. Con un JDK también puedes usar
`javac *.java` y `java Parser`. La aplicación Swing requiere un escritorio
con entorno gráfico. Se probó con JDK 21.

Grafi 3 lee `dibujo.txt` al abrirse y muestra una casa, una persona y un coche.
El botón **Ejecuta** dibuja las instrucciones del cuadro de texto y **Limpia**
lo vacía junto con el lienzo.

Se incluyen `Parser.java` y `ParserVal.java` generados desde `forma.y`.
Para regenerarlos después de editar la gramática, usa `make parser` con BYACC/J
instalado. Puedes indicar su ruta con `make parser BYACCJ=/ruta/a/byaccj`.
