"""Prepara dos bases de ensayo a partir de los cuatro .tbl de la entrega."""
import fcntl
from pathlib import Path
import os
import shutil
import sys

raiz = Path(__file__).resolve().parent.parent
for nombre, cargar_datos in [('revision', True), ('libro', False)]:
    destino = raiz / '.build' / nombre
    destino.mkdir(parents=True, exist_ok=True)
    with (destino / '.lock').open('a') as bloqueo:
        try:
            fcntl.lockf(bloqueo, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            sys.exit(f'Cierra la sesión que usa {destino} y repite make preparar.')
        for archivo in destino.glob('*.tbl'):
            archivo.unlink()
        if cargar_datos:
            for tabla in ('perro', 'pelicula', 'articulo', 'libro'):
                archivo = destino / (tabla + '.tbl')
                temporal = destino / (tabla + '.nuevo')
                shutil.copyfile(raiz / 'datos' / archivo.name, temporal)
                os.replace(temporal, archivo)
print('Ensayo de las cuatro tablas: ./minisql --datos .build/revision')
print('Ensayo de CREATE y CRUD Libro: ./minisql --datos .build/libro')
