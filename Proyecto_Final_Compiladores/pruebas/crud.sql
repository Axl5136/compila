-- SELECT inicial. Esta sección imprime las 40 filas cargadas.
SELECT * FROM Perro ORDER BY nombre;
SELECT * FROM Pelicula ORDER BY titulo;
SELECT * FROM Articulo ORDER BY nombre;
SELECT * FROM Libro ORDER BY titulo;

-- UPDATE de una fila por tabla y lectura de los valores cambiados.
UPDATE Perro SET edad = edad + 1 WHERE nombre = 'Luna';
SELECT nombre, edad FROM Perro WHERE nombre = 'Luna';

UPDATE Pelicula SET director = 'Lana Wachowski y Lilly Wachowski' WHERE titulo = 'Matrix';
SELECT titulo, director FROM Pelicula WHERE titulo = 'Matrix';

UPDATE Articulo SET precio = precio + 2.5, cantidad = cantidad - 3 WHERE nombre = 'Cuaderno' AND cantidad >= 3;
SELECT nombre, precio, cantidad FROM Articulo WHERE nombre = 'Cuaderno';

UPDATE Libro SET editorial = 'Ediciones Era' WHERE titulo = 'Aura';
SELECT titulo, editorial FROM Libro WHERE titulo = 'Aura';

-- DELETE de una fila por tabla. Los conteos esperados son 0 y 9.
DELETE FROM Perro WHERE nombre = 'Toby';
SELECT COUNT(*) FROM Perro WHERE nombre = 'Toby';
SELECT COUNT(*) FROM Perro;

DELETE FROM Pelicula WHERE titulo = 'Wall-E';
SELECT COUNT(*) FROM Pelicula WHERE titulo = 'Wall-E';
SELECT COUNT(*) FROM Pelicula;

DELETE FROM Articulo WHERE nombre = 'Tijeras';
SELECT COUNT(*) FROM Articulo WHERE nombre = 'Tijeras';
SELECT COUNT(*) FROM Articulo;

DELETE FROM Libro WHERE titulo = 'Rayuela';
SELECT COUNT(*) FROM Libro WHERE titulo = 'Rayuela';
SELECT COUNT(*) FROM Libro;

-- Restauración para dejar 10 registros por tabla al terminar la prueba.
INSERT INTO Perro VALUES ('Toby', 'Schnauzer', 1, 'Macho');
INSERT INTO Pelicula VALUES ('Wall-E', 'Andrew Stanton', 2008);
INSERT INTO Articulo VALUES ('Tijeras', 46.75, 10, 'Punta redonda');
INSERT INTO Libro VALUES ('Rayuela', 'Julio Cortázar', 'Sudamericana', 1963);

SELECT * FROM Perro ORDER BY nombre;
SELECT * FROM Pelicula ORDER BY titulo;
SELECT * FROM Articulo ORDER BY nombre;
SELECT * FROM Libro ORDER BY titulo;
