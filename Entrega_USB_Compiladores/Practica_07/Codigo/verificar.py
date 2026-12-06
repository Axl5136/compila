"""Pruebas de integracion de HOC7; solo usa la biblioteca estandar de Python."""

import argparse
import json
import math
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--binary", default=str(ROOT / "calc"))
options, remaining = parser.parse_known_args()
BINARY = str(Path(options.binary).resolve())


class Practica7(unittest.TestCase):
    def run_calc(self, source="", files=(), status=0):
        result = subprocess.run(
            [BINARY, *map(str, files)], input=source, text=True,
            capture_output=True, timeout=20,
        )
        self.assertEqual(result.returncode, status, result.stderr)
        for sanitizer in ("AddressSanitizer", "UndefinedBehaviorSanitizer", "runtime error:"):
            self.assertNotIn(sanitizer, result.stderr)
        return result

    def values(self, result, expected):
        self.assertEqual(result.stdout.split(), list(map(str, expected)))

    def valid(self, source, expected):
        result = self.run_calc(source)
        self.assertEqual(result.stderr, "")
        self.values(result, expected)

    def test_ejemplos_funciones(self):
        # Resultados calculados aparte: factorial de Python y enteros exactos.
        result = self.run_calc((ROOT / "prueba_funciones.txt").read_text())
        self.assertEqual(result.stderr, "")
        self.values(result, [
            5, 2 * 10**20, 10, 84, 120, math.factorial(30), 1, 610,
            1, 2, 3, 3, 2, 1, 111, 8, -1, 10, 11, 303, 315, 5,
            10**30, -5, 1, 0, 11, 111, 1, 2, 4, 42, 84, 6, 2**18, 1003, 1,
        ])

    def test_ejemplos_potencia(self):
        result = self.run_calc((ROOT / "prueba_potencia.txt").read_text())
        self.assertEqual(result.stderr, "")
        self.values(result, [
            2**10, 2**100, 1, (-3)**5, 12345678901234567890**5, 1,
            3**50, 1, 5**40, 1, 2**200, 1, 1,
            *([6**25] * 4), *(10**k for k in range(13)), 4096,
        ])

    def test_factorial_recursivo_300(self):
        self.valid("func fac() { if ($1 == 0) return 1 else return $1 * fac($1-1) }\nfac(300)\n",
                   [math.factorial(300)])

    def test_entrada_factorial70_y_gugol(self):
        result = self.run_calc((ROOT / "entrada.txt").read_text())
        self.assertEqual(result.stderr, "")
        self.values(result, [math.factorial(70), 10**100])
        self.assertEqual(result.stdout, (ROOT / "esperados" / "entrada.txt").read_text())

    def test_funciones_entrada_casos_base_y_llamadas_anidadas(self):
        source = (ROOT / "entrada.txt").read_text() + """
factorial(0)
factorial(1)
potencia(7, 0)
potencia(-3, 5)
potencia(0, 5)
1 + potencia(factorial(3), 2)
"""
        self.valid(source, [math.factorial(70), 10**100, 1, 1, 1, -243, 0, 37])

    def test_argumentos_por_valor_y_asignacion_encadenada(self):
        self.valid("""func cambia() {
    $1 = $2 = $1 + 10
    return $1 + $2
}
x = 7
cambia(x, x)
x
cambia(3 > 2, 8)
""", [34, 7, 22])

    def test_llamadas_con_y_sin_argumentos(self):
        self.valid("""func uno() return 1
func suma() return $1 + $2
proc vacio() { }
vacio()
suma(uno(), suma(uno(), uno()))
uno() + uno()
""", [3, 2])

    def test_return_interrumpe_ciclos_anidados(self):
        self.valid("""func busca() {
    for (;;) {
        while (1) {
            if ($1) return $1
            return 9
        }
    }
    return 999
}
busca(7)
busca(0)
proc termina() {
    for (;;) {
        while (1) { print 8 return }
    }
    print 999
}
termina()
42
""", [7, 9, 8, 42])

    def test_comparaciones_como_argumentos_y_retornos(self):
        self.valid("""func identidad() return $1
func mayor() return $1 > $2
identidad(3 > 2) + identidad(2 > 3)
mayor(9, 3) * 100
if (mayor(3, 9)) print 999 else print 7
""", [1, 100, 7])

    def test_redefiniciones(self):
        self.valid("""func f() return 2
func doble() return f() * 2
doble()
func f() return 7
doble()
proc f() print 8
f()
func f() return 9
f()
""", [4, 14, 8, 9])

    def test_definicion_invalida_conserva_valor_anterior(self):
        for previous, read, expected in (
            ("x = 55", "x", 55),
            ("func x() return 12", "x()", 12),
            ("proc x() print 13", "x()", 13),
        ):
            with self.subTest(previous=previous):
                result = self.run_calc(f"{previous}\nfunc x() return +\n{read}\n")
                self.assertIn("syntax error", result.stderr)
                self.assertEqual(len(result.stderr.splitlines()), 1)
                self.values(result, [expected])

    def test_variable_convertida_en_funcion_da_diagnostico(self):
        result = self.run_calc("x=55\nfunc usa() return x\nfunc x() return 4\nusa()\n42\n")
        self.assertIn("el simbolo ya no es una variable x", result.stderr)
        self.values(result, [42])

    def test_definicion_demasiado_grande_se_deshace(self):
        source = "func f() return 7\nfunc f() { " + "1 " * 700 + "}\nf()\n42\n"
        result = self.run_calc(source)
        self.assertIn("programa demasiado grande", result.stderr)
        self.values(result, [7, 42])

    def test_llamada_compilada_detecta_cambio_func_proc(self):
        cases = (
            "proc f() { }\nproc p() { f() }\nfunc g() { p(5) return 2 }\nfunc f() return 77\n1+g()",
            "func f() return 7\nfunc g() return f()+1\nproc f() { }\ng()",
        )
        for source in cases:
            with self.subTest(source=source):
                result = self.run_calc(source + "\n42\n")
                self.assertIn("la rutina cambio de tipo f", result.stderr)
                self.values(result, [42])

    def test_errores_y_recuperacion(self):
        cases = (
            ("return", "solo se puede usar dentro de una definicion"),
            ("return 7", "solo se puede usar dentro de una definicion"),
            ("$1", "solo se puede usar dentro de una definicion"),
            ("func f() return $0", "argumento $0"),
            ("func f() return $2\nf(1)", "no tiene suficientes argumentos"),
            ("func f() return $1\nf()", "no tiene suficientes argumentos"),
            ("func f() { }\nf()", "(func) no regresa ningun valor"),
            ("proc f() return 1\nf()", "(proc) regresa un valor"),
            ("func f() return 1 / $1\nf(0)", "division entre cero"),
            ("func f() return f()\nf()", "llamada anidada demasiado profunda"),
            ("func f() return $1 * f($1 + 1)\nf(1)", "desbordamiento de pila"),
        )
        for source, diagnostic in cases:
            with self.subTest(source=source):
                result = self.run_calc(source + "\n42\n")
                self.assertIn(diagnostic, result.stderr)
                self.values(result, [42])

    def test_archivo_de_errores(self):
        result = self.run_calc((ROOT / "prueba_funciones_errores.txt").read_text())
        self.assertEqual(len(result.stderr.splitlines()), 12, result.stderr)
        self.values(result, [4, 4, 4, 42])

    def test_regresiones_practicas_4_5_6(self):
        # Capturas de una compilacion aislada de la Practica 6, sin modificarla.
        errors = json.loads((ROOT / "esperados" / "diagnosticos.json").read_text())
        for name, expected_errors in errors.items():
            with self.subTest(archivo=name):
                result = self.run_calc((ROOT / (name + ".txt")).read_text())
                self.assertEqual(result.stdout, (ROOT / "esperados" / (name + ".txt")).read_text())
                actual = [line.partition(": ")[2].split(" cerca de la linea ")[0]
                          for line in result.stderr.splitlines()]
                self.assertEqual(actual, expected_errors)

    def test_serie_de_400_valores(self):
        result = self.run_calc((ROOT / "prueba_for.txt").read_text())
        self.assertEqual(result.stderr, "")
        self.values(result, range(10_000_000, 4_000_000_001, 10_000_000))

    def test_varios_archivos_y_entrada_estandar(self):
        with tempfile.TemporaryDirectory(prefix="hoc7-") as directory:
            first, second = Path(directory) / "uno", Path(directory) / "dos"
            first.write_text("func doble() return $1 * 2")  # sin salto final
            second.write_text("doble(21)\n")
            result = self.run_calc("doble(5)\n", files=(first, second, "-"))
            self.assertEqual(result.stderr, "")
            self.values(result, [42, 10])

    def test_archivo_faltante_continua_con_el_siguiente(self):
        with tempfile.TemporaryDirectory(prefix="hoc7-") as directory:
            first, missing, last = (Path(directory) / name for name in ("uno", "falta", "tres"))
            first.write_text("11\n")
            last.write_text("22\n")
            result = self.run_calc(files=(first, missing, last), status=1)
            self.assertIn(f"no se puede abrir {missing}", result.stderr)
            self.values(result, [11, 22])

    def test_numero_de_linea_se_reinicia_por_archivo(self):
        with tempfile.TemporaryDirectory(prefix="hoc7-") as directory:
            first, second = Path(directory) / "uno", Path(directory) / "dos"
            first.write_text("1\n2\n")
            second.write_text("desconocido\n42\n")
            result = self.run_calc(files=(first, second))
            self.assertIn(f"en {second} cerca de la linea 1", result.stderr)
            self.values(result, [1, 2, 42])

    def test_definicion_incompleta_no_ejecuta_codigo(self):
        with tempfile.TemporaryDirectory(prefix="hoc7-") as directory:
            first, second = Path(directory) / "uno", Path(directory) / "dos"
            first.write_text("func f() return 7\nfunc f() {\nprint 999")
            second.write_text("f()\n42\n")
            result = self.run_calc(files=(first, second))
            self.assertIn("syntax error", result.stderr)
            self.values(result, [7, 42])


if __name__ == "__main__":
    unittest.main(argv=[__file__, *remaining], verbosity=2)
