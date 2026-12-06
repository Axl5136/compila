-- =====================================================================
--  DEMO CRUD  --  version para un gestor tradicional
--  Probado en PostgreSQL 16 y SQLite 3. Compatible con MySQL.
--
--  Como ejecutarlo:
--    PostgreSQL : psql -d <base> -f demo_estandar.sql
--    MySQL      : mysql -u <usuario> -p <base> < demo_estandar.sql
--    SQLite     : sqlite3 prueba.db < demo_estandar.sql
--                 (para ver encabezados: sqlite3 -header -column prueba.db < demo_estandar.sql)
--
--  Contiene EXACTAMENTE las mismas sentencias que demo_minisql.sql.
--  Los numeros de punto flotante son multiplos de 0.25 para que se
--  representen sin error de redondeo en cualquier gestor (incluido
--  el FLOAT de precision simple de MySQL).
-- =====================================================================


-- =========================== C: CREATE ===============================
CREATE TABLE alumnos (id INT, nombre TEXT, carrera TEXT, promedio FLOAT);

INSERT INTO alumnos VALUES (1, 'Ana',   'Sistemas', 9.5);
INSERT INTO alumnos VALUES (2, 'Luis',  'Sistemas', 7.25);
INSERT INTO alumnos VALUES (3, 'Jose',  'Civil',    8.75);
INSERT INTO alumnos VALUES (4, 'Maria', 'Civil',    6.25);
INSERT INTO alumnos (id, nombre, carrera) VALUES (5, 'Pedro', 'Sistemas');


-- ============================ R: READ ================================
-- R1. Todos los registros
SELECT * FROM alumnos ORDER BY id;

-- R2. Filtro numerico, orden descendente
SELECT nombre, promedio FROM alumnos WHERE promedio >= 8 ORDER BY promedio DESC;

-- R3. Filtro compuesto con AND
SELECT id, nombre FROM alumnos WHERE carrera = 'Civil' AND promedio > 7 ORDER BY id;

-- R4. Valores nulos
SELECT id, nombre FROM alumnos WHERE promedio IS NULL ORDER BY id;

-- R5. Conteo
SELECT COUNT(*) FROM alumnos;


-- =========================== U: UPDATE ===============================
UPDATE alumnos SET promedio = promedio + 0.5 WHERE carrera = 'Civil';
UPDATE alumnos SET promedio = 7.75 WHERE id = 5;

-- R6. Comprobar los cambios
SELECT * FROM alumnos ORDER BY id;


-- =========================== D: DELETE ===============================
DELETE FROM alumnos WHERE promedio < 7.5;

-- R7. Comprobar el borrado
SELECT * FROM alumnos ORDER BY id;
SELECT COUNT(*) FROM alumnos;

DROP TABLE alumnos;
