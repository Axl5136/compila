#define _POSIX_C_SOURCE 200809L
/* Persistencia legible: cada .tbl contiene el esquema y las filas de UNA tabla.
 * Se escribe un temporal y se sustituye el archivo mediante rename(). */
#include "sql.h"
#include <errno.h>
#include <fcntl.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int restaurando;
static const char *carpeta;
static int candado = -1;

static char *ruta(const char *nombre, const char *extension)
{
    size_t n = strlen(carpeta) + strlen(nombre) + strlen(extension) + 2;
    char *p = emalloc(n);
    snprintf(p, n, "%s/%s%s", carpeta, nombre, extension);
    return p;
}

void abrir_almacen(const char *directorio)
{
    char *archivo;
    struct flock bloqueo = {0};
    bloqueo.l_type = F_WRLCK;
    bloqueo.l_whence = SEEK_SET;
    carpeta = directorio;
    if (mkdir(carpeta, 0755) < 0 && errno != EEXIST)
        execerror("no puedo crear el directorio de tablas", carpeta);
    archivo = ruta(".lock", "");
    candado = open(archivo, O_CREAT | O_RDWR, 0600);
    free(archivo);
    if (candado < 0 || fcntl(candado, F_SETLK, &bloqueo) < 0)
        execerror("almacen ocupado o inaccesible", carpeta);
    atexit(cerrar_almacen);
}

void cerrar_almacen(void)
{
    if (candado >= 0) {
        close(candado);
        candado = -1;
    }
}

int almacen_activo(void)
{
    return carpeta != NULL && !restaurando;
}

void escribir_tabla(FILE *fp, Tabla *t)
{
    static const char *tipos[] = { "", "INT", "FLOAT", "TEXT" };
    Fila *f;
    int j;
    fprintf(fp, "CREATE TABLE %s (", t->nombre);
    for (j = 0; j < t->ncols; j++)
        fprintf(fp, "%s%s %s", j ? ", " : "", t->cols[j].nombre, tipos[t->cols[j].tipo]);
    fputs(");\n", fp);
    for (f = t->filas; f; f = f->sig) {
        fprintf(fp, "INSERT INTO %s VALUES (", t->nombre);
        for (j = 0; j < t->ncols; j++) {
            Datum d = f->celdas[j];
            const char *p;
            if (j) fputs(", ", fp);
            if (d.tipo == V_NULL) {
                fputs("NULL", fp);
            } else if (d.tipo == V_NUM) {
                fprintf(fp, "%.*g", DBL_DECIMAL_DIG, d.num);
            } else {
                fputc('\'', fp);
                for (p = d.str; *p; p++) {
                    if (*p == '\'') fputc('\'', fp);
                    fputc(*p, fp);
                }
                fputc('\'', fp);
            }
        }
        fputs(");\n", fp);
    }
}

int guardar_tabla(Tabla *t)
{
    char *destino, *temporal;
    FILE *fp;
    int fd, correcto;
    if (!almacen_activo())
        return 1;
    destino = ruta(t->nombre, ".tbl");
    temporal = ruta(t->nombre, ".tmp.XXXXXX");
    fd = mkstemp(temporal);
    fp = fd >= 0 ? fdopen(fd, "w") : NULL;
    correcto = fp != NULL;
    if (fp) {
        fputs("-- MiniSQL tabla v1\n", fp);
        escribir_tabla(fp, t);
        if (fflush(fp) != 0 || ferror(fp) || fsync(fd) != 0)
            correcto = 0;
        if (fclose(fp) != 0)
            correcto = 0;
        if (correcto && rename(temporal, destino) != 0)
            correcto = 0;
    } else if (fd >= 0) {
        close(fd);
    }
    if (!correcto)
        unlink(temporal);
    free(temporal);
    free(destino);
    return correcto;
}

int borrar_archivo_tabla(const char *nombre)
{
    char *archivo;
    int correcto;
    if (!almacen_activo())
        return 1;
    archivo = ruta(nombre, ".tbl");
    correcto = unlink(archivo) == 0 || errno == ENOENT;
    free(archivo);
    return correcto;
}
