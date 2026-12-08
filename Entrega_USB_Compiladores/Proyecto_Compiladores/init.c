/* init.c  --  Instala las palabras clave en la tabla de simbolos.
 * El analizador lexico las reconoce con lookup(): si el identificador
 * ya existe con un token como "tipo", devuelve ese token.             */
#include "sql.h"
#include "y.tab.h"

static struct {
    char *name;
    int   kval;
} keywords[] = {
    { "create",   CREATE   },  { "table",    TABLE    },
    { "drop",     DROP     },  { "insert",   INSERT   },
    { "into",     INTO     },  { "values",   VALUES   },
    { "select",   SELECT   },  { "from",     FROM     },
    { "where",    WHERE    },  { "update",   UPDATE   },
    { "set",      SET      },  { "delete",   DELETE   },
    { "show",     SHOW     },  { "tables",   TABLES   },
    { "describe", DESCRIBE },  { "trace",    TRACE    },
    { "on",       ON       },  { "off",      OFF      },
    { "and",      AND      },  { "or",       OR       },
    { "not",      NOT      },  { "is",       IS       },
    { "null",     NULO     },
    { "order",    ORDER    },  { "by",       BY       },
    { "asc",      ASC      },  { "desc",     DESC     },
    { "count",    COUNT    },
    { "save",     SAVE     },  { "load",     LOAD     },
    { "int",      TK_INT   },  { "integer",  TK_INT   },
    { "float",    TK_FLOAT },  { "text",     TK_TEXT  },
    { 0, 0 }
};

void init(void)                        /* instalar palabras clave       */
{
    int i;
    for (i = 0; keywords[i].name; i++)
        install(keywords[i].name, keywords[i].kval);
}
