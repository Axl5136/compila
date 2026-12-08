"""Pruebas de integración del ejecutable MiniSQL."""

import argparse
import fcntl
from contextlib import closing
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import time
from tempfile import TemporaryDirectory
import unittest


RAIZ = Path(__file__).resolve().parent.parent
PRUEBAS = RAIZ / "pruebas"
BASE = [PRUEBAS / "esquema.sql", PRUEBAS / "datos.sql"]
CAMPOS = {
    "perro": [("nombre", "TEXT"), ("raza", "TEXT"), ("edad", "INT"), ("genero", "TEXT")],
    "pelicula": [("titulo", "TEXT"), ("director", "TEXT"), ("anio", "INT")],
    "articulo": [("nombre", "TEXT"), ("precio", "FLOAT"), ("cantidad", "INT"), ("descripcion", "TEXT")],
    "libro": [("titulo", "TEXT"), ("autor", "TEXT"), ("editorial", "TEXT"), ("anio", "INT")],
}
RESUMEN = re.compile(r"\((\d+) filas?\)")


def resultados(texto):
    """Lee encabezados y celdas de las tablas ASCII de la demostración."""
    consultas, tabla = [], []
    for linea in texto.splitlines():
        if linea.startswith("|"):
            tabla.append(tuple(p.strip() for p in linea[1:-1].split("|")))
        elif (pie := RESUMEN.fullmatch(linea)):
            if not tabla or len(tabla) - 1 != int(pie[1]):
                raise ValueError(f"Cantidad de filas incorrecta en la salida {linea}")
            consultas.append((tabla[0], tabla[1:]))
            tabla = []
    if tabla:
        raise ValueError("Resultado de SELECT sin cantidad de filas")
    return consultas


def texto_sqlite(valor):
    if valor is None:
        return "NULL"
    return format(valor, ".10g") if isinstance(valor, float) else str(valor)


def consultas_sqlite(archivos):
    """Ejecuta los mismos guiones con un motor independiente en memoria."""
    consultas = []
    with closing(sqlite3.connect(":memory:")) as conexion:
        for archivo in archivos:
            comando = ""
            for linea in archivo.read_text(encoding="utf-8").splitlines(keepends=True):
                if not linea.strip() or linea.lstrip().startswith("--"):
                    continue
                comando += linea
                if not sqlite3.complete_statement(comando):
                    continue
                cursor = conexion.execute(comando)
                if cursor.description:
                    encabezado = tuple("count" if c[0].upper() == "COUNT(*)" else c[0] for c in cursor.description)
                    filas = [tuple(texto_sqlite(valor) for valor in fila) for fila in cursor]
                    consultas.append((encabezado, filas))
                comando = ""
            if comando.strip():
                raise ValueError(f"Sentencia incompleta en {archivo}")
    return consultas


class MiniSQL(unittest.TestCase):
    def correr(self, *, archivos=(), entrada="", directorio=RAIZ, traza=False, almacen=None):
        opciones = ["-t"] if traza else []
        opciones += ["--datos", str(almacen)] if almacen else ["--memoria"]
        ejecucion = subprocess.run(
            [str(self.binario), *opciones, *map(str, archivos)],
            cwd=directorio,
            input=entrada,
            text=True,
            encoding="utf-8",
            capture_output=True,
            timeout=10,
            env={**os.environ, "LC_ALL": "C"},
        )
        self.assertNotRegex(ejecucion.stderr, r"Sanitizer|runtime error:")
        return ejecucion

    def correcto(self, ejecucion):
        self.assertEqual(ejecucion.returncode, 0, ejecucion.stderr)
        self.assertEqual(ejecucion.stderr, "")
        return ejecucion.stdout

    def filas(self, ejecucion):
        return [filas for _, filas in resultados(ejecucion.stdout)]

    def test_esquema_y_cuarenta_registros(self):
        descripcion = "\n".join(f"DESCRIBE {tabla};" for tabla in CAMPOS)
        salida = self.correcto(self.correr(archivos=[*BASE, "-"], entrada="SHOW TABLES;\n" + descripcion))
        self.assertEqual(salida.splitlines().count("1 fila insertada."), 40)
        _, catalogo = salida.split("\nTablas:\n", 1)
        catalogo, *secciones = catalogo.split("\nTabla ")
        listado = re.findall(r"^  (\w+)\s+\((\d+) columnas, (\d+) filas\)$", catalogo, re.MULTILINE)
        self.assertEqual(listado, [(t, str(len(CAMPOS[t])), "10") for t in sorted(CAMPOS)])
        campos = {}
        for seccion in secciones:
            nombre, *lineas = seccion.splitlines()
            campos[nombre] = [tuple(linea.split()) for linea in lineas]
        self.assertEqual(campos, CAMPOS)

    def test_crud_cuatro_tablas(self):
        archivos = [*BASE, PRUEBAS / "crud.sql"]
        salida = self.correcto(self.correr(archivos=archivos))
        vistas = resultados(salida)
        self.assertEqual(vistas, consultas_sqlite(archivos))
        self.assertEqual(len(vistas), 20)
        self.assertEqual([len(filas) for _, filas in vistas[:4]], [10] * 4)
        self.assertEqual([filas for _, filas in vistas[4:8]], [
            [("Luna", "5")],
            [("Matrix", "Lana Wachowski y Lilly Wachowski")],
            [("Cuaderno", "61", "17")],
            [("Aura", "Ediciones Era")],
        ])
        self.assertEqual([filas for _, filas in vistas[8:16]], [[("0",)], [("9",)]] * 4)
        self.assertEqual([len(filas) for _, filas in vistas[16:]], [10] * 4)
        self.assertEqual(salida.splitlines().count("1 fila actualizada."), 4)
        self.assertEqual(salida.splitlines().count("1 fila eliminada."), 4)

    def test_demostracion_del_repositorio_base(self):
        archivos = [RAIZ / "demo_minisql.sql"]
        salida = self.correcto(self.correr(archivos=archivos))
        self.assertEqual(resultados(salida), consultas_sqlite(archivos))
        self.assertIn("Tabla 'alumnos' eliminada.", salida)

    def test_diagnosticos_y_recuperacion(self):
        ejecucion = self.correr(entrada="""CREATE TABLE registro (n INT);
SELECT FROM registro;
SELECT n FROM registro WHERE ausente = 1;
UPDATE registro SET ausente = 2;
DELETE FROM registro WHERE ausente = 1;
INSERT INTO registro VALUES ('mal');
INSERT INTO registro VALUES (1e+);
INSERT INTO registro VALUES (1e999);
INSERT INTO registro VALUES (1e300 * 1e300);
INSERT INTO registro VALUES (1.5);
INSERT INTO registro VALUES (7) 'sin cerrar
INSERT INTO registro VALUES (3);
SELECT n FROM registro;
""")
        self.assertEqual(ejecucion.returncode, 1, ejecucion.stderr)
        for mensaje in ("error de sintaxis", "espera un numero", "numerico invalido",
                        "numerico fuera de rango", "resultado numerico fuera de rango",
                        "espera un entero", "cadena sin cerrar"):
            self.assertIn(mensaje, ejecucion.stderr)
        self.assertEqual(ejecucion.stderr.count("columna desconocida 'ausente'"), 3)
        self.assertEqual(ejecucion.stdout.count("1 fila insertada."), 1)
        self.assertEqual(self.filas(ejecucion), [[("3",)]])

    def test_validacion_antes_de_actualizar_o_borrar(self):
        ejecucion = self.correr(entrada="""CREATE TABLE registro (a INT, b INT);
INSERT INTO registro VALUES (1, 5);
INSERT INTO registro VALUES (2, 0);
UPDATE registro SET a = b / b;
SELECT * FROM registro ORDER BY a;
DELETE FROM registro WHERE 1.0 / b > 0;
SELECT * FROM registro ORDER BY a;
UPDATE registro SET a = b, b = a WHERE a = 1;
SELECT * FROM registro ORDER BY a;
""")
        self.assertEqual(ejecucion.returncode, 1, ejecucion.stderr)
        self.assertEqual(ejecucion.stderr.count("division entre cero"), 2)
        original = [("1", "5"), ("2", "0")]
        self.assertEqual(self.filas(ejecucion), [original, original, [("2", "0"), ("5", "1")]])

    def test_guardar_y_recuperar(self):
        with TemporaryDirectory(dir=RAIZ / ".build") as directorio:
            ejecucion = self.correr(directorio=directorio, entrada="""CREATE TABLE registro (n FLOAT, nombre TEXT);
INSERT INTO registro VALUES (0.0000001, 'D''Angelo');
INSERT INTO registro (n) VALUES (1.2345678901234567e22);
SELECT * FROM registro ORDER BY n;
SAVE 'respaldo.sql';
DROP TABLE registro;
LOAD 'respaldo.sql';
SELECT * FROM registro ORDER BY n;
SELECT COUNT(*) FROM registro WHERE n = 1.2345678901234567e22 AND nombre IS NULL;
""")
            self.assertTrue((Path(directorio) / "respaldo.sql").is_file())
        salida = self.correcto(ejecucion)
        self.assertIn("Archivo 'respaldo.sql' cargado.", salida)
        anterior, posterior, verificacion = self.filas(ejecucion)
        self.assertEqual(anterior, posterior)
        self.assertEqual(posterior[0], ("1e-07", "D'Angelo"))
        self.assertEqual(verificacion, [("1",)])

    def test_carga_anidada_interrumpida_y_recuperacion(self):
        with TemporaryDirectory(dir=RAIZ / ".build") as directorio:
            carpeta = Path(directorio)
            (carpeta / "interior.sql").write_text("CREATE TABLE registro (n INT);\nSELECT FROM registro;\nINSERT INTO registro VALUES (99);\n", encoding="utf-8")
            (carpeta / "exterior.sql").write_text("LOAD 'interior.sql';\nINSERT INTO registro VALUES (98);\n", encoding="utf-8")
            ejecucion = self.correr(directorio=carpeta, entrada="LOAD 'exterior.sql';\nSELECT COUNT(*) FROM registro;\nINSERT INTO registro VALUES (42);\nSELECT n FROM registro;\n")
        self.assertEqual(ejecucion.returncode, 1, ejecucion.stderr)
        self.assertIn("en interior.sql (linea 2)", ejecucion.stderr)
        self.assertEqual(ejecucion.stdout.count("Carga interrumpida por un error"), 2)
        self.assertEqual(self.filas(ejecucion), [[("0",)], [("42",)]])

    def test_archivo_ausente_y_entrada_estandar(self):
        with TemporaryDirectory(dir=RAIZ / ".build") as directorio:
            ejecucion = self.correr(directorio=directorio, archivos=["no_existe.sql", "-"], entrada="CREATE TABLE t (id INT);\nSELECT COUNT(*) FROM t;\n")
        self.assertEqual(ejecucion.returncode, 1, ejecucion.stderr)
        self.assertIn("no puedo abrir el archivo 'no_existe.sql'", ejecucion.stderr)
        self.assertEqual(self.filas(ejecucion), [[("0",)]])

    def test_traza_de_codigo_y_pila(self):
        ejecucion = self.correr(traza=True, entrada="CREATE TABLE t (id INT);\nINSERT INTO t VALUES (2);\nSELECT id FROM t WHERE id > 1;\n")
        salida = self.correcto(ejecucion)
        self.assertIn("--- codigo generado ---", salida)
        self.assertRegex(salida, r"\bselect\s+@\d+ @\d+ t 1")
        self.assertIn("pila=[2, 1]", salida)
        self.assertEqual(self.filas(ejecucion), [[("2",)]])

    def test_tbl_reabre_cuarenta_registros_y_actualizaciones(self):
        with TemporaryDirectory(dir=RAIZ / ".build") as tmp:
            almacen = Path(tmp) / "datos"
            self.correcto(self.correr(almacen=almacen, archivos=BASE))
            self.assertEqual(sorted(p.name for p in almacen.glob('*.tbl')),
                             ['articulo.tbl', 'libro.tbl', 'pelicula.tbl', 'perro.tbl'])
            for archivo in almacen.glob('*.tbl'):
                texto = archivo.read_text(encoding='utf-8')
                self.assertTrue(texto.startswith('-- MiniSQL tabla v1\nCREATE TABLE '))
                self.assertEqual(texto.count('INSERT INTO '), 10)
            consultas = ''.join(f'SELECT COUNT(*) FROM {t};' for t in CAMPOS)
            salida = self.correr(almacen=almacen, entrada=consultas)
            self.correcto(salida)
            self.assertEqual(self.filas(salida), [[('10',)]] * 4)
            self.correcto(self.correr(almacen=almacen, entrada="UPDATE Perro SET edad = 9 WHERE nombre = 'Luna'; DELETE FROM Libro WHERE titulo = 'Aura';"))
            salida = self.correr(almacen=almacen, entrada="SELECT edad FROM Perro WHERE nombre = 'Luna'; SELECT COUNT(*) FROM Libro;")
            self.correcto(salida)
            self.assertEqual(self.filas(salida), [[('9',)], [('9',)]])

    def test_tbl_crud_libro_persistente_y_drop(self):
        with TemporaryDirectory(dir=RAIZ / '.build') as tmp:
            base = dict(almacen=Path(tmp) / 'tablas')
            self.correcto(self.correr(**base, entrada="CREATE TABLE Libro (titulo TEXT, autor TEXT, editorial TEXT, anio INT); INSERT INTO Libro VALUES ('Pedro Páramo', 'Juan Rulfo', 'FCE', 1955);"))
            self.correcto(self.correr(**base, entrada="UPDATE Libro SET editorial = 'Fondo de Cultura Económica' WHERE titulo = 'Pedro Páramo';"))
            salida = self.correr(**base, entrada='SELECT * FROM Libro;')
            self.correcto(salida)
            self.assertEqual(self.filas(salida), [[('Pedro Páramo', 'Juan Rulfo', 'Fondo de Cultura Económica', '1955')]])
            self.correcto(self.correr(**base, entrada="DELETE FROM Libro WHERE titulo = 'Pedro Páramo';"))
            salida = self.correr(**base, entrada='SELECT COUNT(*) FROM Libro;')
            self.correcto(salida)
            self.assertEqual(self.filas(salida), [[('0',)]])
            self.correcto(self.correr(**base, entrada='DROP TABLE Libro;'))
            self.assertFalse((base['almacen'] / 'libro.tbl').exists())
            self.assertIn('No hay tablas.', self.correcto(self.correr(**base, entrada='SHOW TABLES;')))

    def test_tbl_error_escritura_restaura_memoria(self):
        with TemporaryDirectory(dir=RAIZ / '.build') as tmp:
            almacen = Path(tmp) / 'datos'
            for orden in ("INSERT INTO t VALUES (2);", "UPDATE t SET n = 2;", "DELETE FROM t;"):
                self.correcto(self.correr(almacen=almacen, entrada='CREATE TABLE t (n INT); INSERT INTO t VALUES (1);'))
                # El proceso ya cargó el archivo cuando lee stdin. Se impide el rename
                # mediante un directorio en el destino, sin depender de permisos root.
                proceso = subprocess.Popen([str(self.binario), '--datos', str(almacen)],
                                           stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
                destino = almacen / 't.tbl'
                # Confirmar que el proceso tiene el bloqueo antes de alterar el destino.
                for _ in range(200):
                    with (almacen / '.lock').open('r+') as lock:
                        try:
                            fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                        except BlockingIOError:
                            break
                    time.sleep(.01)
                else:
                    proceso.kill()
                    self.fail('El ejecutable no abrió el almacén')
                # La carga termina antes de aceptar una sentencia. Una consulta inicial
                # confirma que ya está listo para el caso de fallo.
                proceso.stdin.write('SELECT COUNT(*) FROM t;\n')
                proceso.stdin.flush()
                linea = proceso.stdout.readline()
                while linea.strip() != '(1 fila)':
                    self.assertTrue(linea, 'El proceso terminó antes de la consulta inicial')
                    linea = proceso.stdout.readline()
                destino.unlink()
                destino.mkdir()
                salida, error = proceso.communicate(orden + '\nSELECT n FROM t;\n', timeout=10)
                self.assertEqual(proceso.returncode, 1, error)
                self.assertNotRegex(error, r'Sanitizer|runtime error:')
                self.assertIn('no puedo guardar', error)
                self.assertEqual([f for _, f in resultados(salida)], [[('1',)]])
                self.assertEqual(list(almacen.glob('*.tmp.*')), [])
                destino.rmdir()

    def test_tbl_archivo_invalido_se_diagnostica(self):
        with TemporaryDirectory(dir=RAIZ / '.build') as tmp:
            p = Path(tmp) / 'rota.tbl'
            p.write_text('CREATE TABLE rota (n INT); INSERT INTO rota VALUES (1); SELECT FROM rota;', encoding='utf-8')
            original = p.read_bytes()
            salida = self.correr(almacen=tmp, entrada='SHOW TABLES;')
            self.assertEqual(salida.returncode, 1)
            self.assertIn('error de sintaxis', salida.stderr)
            self.assertEqual(p.read_bytes(), original)

    def test_tbl_bloqueo_evitar_dos_escritores(self):
        with TemporaryDirectory(dir=RAIZ / '.build') as tmp:
            with (Path(tmp) / '.lock').open('w') as lock:
                fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                salida = self.correr(almacen=tmp, entrada='CREATE TABLE t (n INT);')
            self.assertEqual(salida.returncode, 1)
            self.assertIn('almacen ocupado o inaccesible', salida.stderr)
            self.assertFalse((Path(tmp) / 't.tbl').exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binario", type=Path, default=RAIZ / "minisql")
    args = parser.parse_args()
    MiniSQL.binario = args.binario.resolve()
    (RAIZ / ".build").mkdir(exist_ok=True)
    unittest.main(argv=[__file__], verbosity=2)
