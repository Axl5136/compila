CREATE TABLE Libro (titulo TEXT, autor TEXT, editorial TEXT, anio INT);
INSERT INTO Libro VALUES ('Pedro Páramo', 'Juan Rulfo', 'FCE', 1955);
SELECT * FROM Libro;
UPDATE Libro SET editorial = 'Fondo de Cultura Económica' WHERE titulo = 'Pedro Páramo';
SELECT * FROM Libro;
DELETE FROM Libro WHERE titulo = 'Pedro Páramo';
SELECT COUNT(*) FROM Libro;
DROP TABLE Libro;
SHOW TABLES;
