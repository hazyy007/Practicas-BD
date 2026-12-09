/*
 * Fichero: utils.c
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Implementacion de las operaciones sobre ficheros binarios de
 * datos (.dat) e indices en arbol binario de busqueda (.idx).
 */

#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include "utils.h"

int no_deleted_registers = NO_DELETED_REGISTERS;

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Genera el nombre del fichero de indice cambiando la extension
 * de fileName por ".idx" (o aniadiendola si no tiene extension).
 */
void replaceExtensionByIdx(const char *fileName, char *indexName) {
    char *dot = NULL;

    /* Paso 1: Comprobar parametros de entrada */
    if (fileName == NULL || indexName == NULL) {
        return;
    }

    /* Paso 2: Copiar el nombre original y localizar el ultimo punto */
    strcpy(indexName, fileName);
    dot = strrchr(indexName, '.');

    /* Paso 3: Sustituir la extension existente o aniadir ".idx" al final */
    if (dot != NULL) {
        strcpy(dot, ".idx");
    } else {
        strcat(indexName, ".idx");
    }
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Crea el fichero de indice si no existe inicializando su cabecera
 * (raiz = -1, primer borrado = -1). Si ya existe, valida que su
 * tamanio y cabecera sean coherentes.
 */
bool createIndex(const char *indexName) {
    FILE *fp = NULL;
    int raiz, borrado;
    long tam, numeroNodos;

    if (indexName == NULL) {
        return false;
    }

    /* Paso 1: Intentar abrir el fichero de indice en modo lectura binaria */
    fp = fopen(indexName, "rb");

    if (fp != NULL) {
        /* Paso 2a: Si ya existe, verificar que el tamanio corresponde a
         * cabecera + un numero entero de nodos */
        if (fseek(fp, 0, SEEK_END) != 0) {
            fclose(fp);
            return false;
        }

        tam = ftell(fp);

        if (tam < INDEX_HEADER_SIZE || tam > INT_MAX ||
            (tam - INDEX_HEADER_SIZE) % sizeof(Node) != 0) {
            fprintf(stderr, "El fichero de indice no es valido.\n");
            fclose(fp);
            return false;
        }

        numeroNodos = (tam - INDEX_HEADER_SIZE) / sizeof(Node);

        /* Paso 2b: Leer la cabecera y comprobar que raiz y borrado estan en rango */
        if (fseek(fp, 0, SEEK_SET) != 0 ||
            fread(&raiz, sizeof(int), 1, fp) != 1 ||
            fread(&borrado, sizeof(int), 1, fp) != 1 ||
            raiz < -1 || raiz >= numeroNodos ||
            borrado < -1 || borrado >= numeroNodos) {
            fclose(fp);
            return false;
        }

        return fclose(fp) == 0;
    }

    /* Si fallo al abrir por un motivo distinto a que no exista, devolver error */
    if (errno != ENOENT) {
        fprintf(stderr, "Error al abrir el indice.\n");
        return false;
    }

    /* Paso 3: Si no existe, crear el fichero e inicializar raiz y borrado a -1 */
    fp = fopen(indexName, "wb");

    if (fp == NULL) {
        return false;
    }

    if (fwrite(&no_deleted_registers, sizeof(int), 1, fp) != 1 ||
        fwrite(&no_deleted_registers, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        return false;
    }

    return fclose(fp) == 0;
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Comprueba si existe la tabla (.dat); si no existe, la crea e
 * inicializa su cabecera de registros borrados a -1. Despues llama
 * a createIndex para asegurar la existencia del indice (.idx).
 */
bool createTable(const char *tableName) {
    FILE *fp = NULL;
    char *indexName = NULL;
    bool res = false;

    if (tableName == NULL) {
        return false;
    }

    /* Paso 1: Comprobar si el fichero de datos ya existe */
    fp = fopen(tableName, "rb");

    if (fp != NULL) {
        if (fclose(fp) != 0) {
            return false;
        }
    } else {
        /* Si el error no es fichero inexistente, abortar */
        if (errno != ENOENT) {
            fprintf(stderr, "Error al abrir la tabla.\n");
            return false;
        }

        /* Paso 2: Crear el fichero de datos y escribir cabecera con -1 */
        fp = fopen(tableName, "wb");

        if (fp == NULL) {
            return false;
        }

        if (fwrite(&no_deleted_registers, sizeof(int), 1, fp) != 1) {
            fclose(fp);
            return false;
        }

        if (fclose(fp) != 0) {
            return false;
        }
    }

    /* Paso 3: Construir el nombre del fichero .idx y llamar a createIndex */
    indexName = (char *)malloc(strlen(tableName) + 5);

    if (indexName == NULL) {
        return false;
    }

    replaceExtensionByIdx(tableName, indexName);
    res = createIndex(indexName);

    free(indexName);
    return res;
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Imprime en preorden el arbol binario de busqueda del fichero
 * de indice hasta la profundidad indicada en level. Realiza un
 * recorrido iterativo leyendo solo el nodo actual de disco y
 * apoyandose en el puntero al padre para retroceder.
 */
void printTree(size_t level, const char *indexName) {
    FILE *fichero;
    Node nodo;
    long tam, numeroNodos, pasos = 0;
    int raiz, actual, anterior = -1, siguiente;
    size_t profundidad = 0, i;
    char lado = ' ';

    if (indexName == NULL) {
        return;
    }

    /* Paso 1: Abrir el fichero de indice y validar su estructura basica */
    fichero = fopen(indexName, "rb");

    if (fichero == NULL) {
        fprintf(stderr, "Error al abrir el indice.\n");
        return;
    }

    if (fseek(fichero, 0, SEEK_END) != 0) {
        fclose(fichero);
        return;
    }

    tam = ftell(fichero);

    if (tam < INDEX_HEADER_SIZE ||
        (tam - INDEX_HEADER_SIZE) % sizeof(Node) != 0) {
        fprintf(stderr, "El fichero de indice no es valido.\n");
        fclose(fichero);
        return;
    }

    numeroNodos = (tam - INDEX_HEADER_SIZE) / sizeof(Node);

    /* Paso 2: Leer el identificador del nodo raiz desde la cabecera */
    if (fseek(fichero, 0, SEEK_SET) != 0 ||
        fread(&raiz, sizeof(int), 1, fichero) != 1) {
        fclose(fichero);
        return;
    }

    actual = raiz;

    /* Paso 3: Recorrido iterativo en preorden usando actual y anterior */
    while (actual != -1) {
        /* Proteccion frente a enlaces fuera de rango o ciclos corruptos */
        if (actual < 0 || actual >= numeroNodos ||
            ++pasos > 3 * numeroNodos) {
            fprintf(stderr, "Los enlaces del indice no son validos.\n");
            fclose(fichero);
            return;
        }

        /* Leer de disco unicamente el nodo actual */
        if (fseek(fichero, INDEX_HEADER_SIZE +
                  (long)actual * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fprintf(stderr, "Error al leer un nodo.\n");
            fclose(fichero);
            return;
        }

        /* Validar los punteros del nodo leido */
        if (nodo.left < -1 || nodo.left >= numeroNodos ||
            nodo.right < -1 || nodo.right >= numeroNodos ||
            nodo.parent < -1 || nodo.parent >= numeroNodos ||
            nodo.left == actual || nodo.right == actual ||
            nodo.parent == actual ||
            (actual == raiz && nodo.parent != -1)) {
            fprintf(stderr, "Los enlaces del nodo no son validos.\n");
            fclose(fichero);
            return;
        }

        /* Por defecto, al terminar con un nodo se sube hacia su padre */
        siguiente = nodo.parent;

        if (anterior == nodo.parent) {
            /* Paso 3a: Venimos desde el padre (primera visita -> imprimir) */
            for (i = 0; i < profundidad; i++) {
                printf("    ");
            }

            if (profundidad != 0) {
                printf("%c ", lado);
            }

            printf("%.*s (%d): %d\n",
                   PK_SIZE, nodo.book_id, actual, nodo.offset);

            /* Si no hemos alcanzado el nivel maximo, bajar primero a izquierda
             * y si no existe, a derecha */
            if (profundidad < level) {
                if (nodo.left != -1) {
                    siguiente = nodo.left;
                    lado = 'l';
                } else if (nodo.right != -1) {
                    siguiente = nodo.right;
                    lado = 'r';
                }
            }
        } else if (anterior == nodo.left) {
            /* Paso 3b: Volvemos del hijo izquierdo -> explorar hijo derecho */
            if (profundidad < level && nodo.right != -1) {
                siguiente = nodo.right;
                lado = 'r';
            }
        } else if (anterior != nodo.right) {
            /* Paso 3c: Si no venimos ni del padre ni de ningun hijo, error */
            fprintf(stderr, "El enlace al padre no es valido.\n");
            fclose(fichero);
            return;
        }

        /* Paso 4: Actualizar profundidad y avanzar al siguiente nodo */
        if (siguiente == nodo.parent) {
            if (profundidad > 0) {
                profundidad--;
            }
        } else {
            profundidad++;
        }

        anterior = actual;
        actual = siguiente;
    }

    fclose(fichero);
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Busca book_id en el arbol binario del fichero de indice.
 * Si la encuentra, devuelve true y guarda en nodeIDOrDataOffset
 * el offset en el fichero .dat. Si no existe, devuelve false y
 * guarda el ID del ultimo nodo visitado (o -1 si el arbol esta vacio).
 */
bool findKey(const char *book_id, const char *indexName,
             int *nodeIDOrDataOffset) {
    FILE *fichero;
    Node nodo;
    int actual, comparacion;
    long tam, numeroNodos, pasos = 0;

    errno = 0;

    /* Paso 1: Validar punteros de entrada */
    if (book_id == NULL || indexName == NULL ||
        nodeIDOrDataOffset == NULL) {
        errno = EIO;
        return false;
    }

    *nodeIDOrDataOffset = -1;

    /* Paso 2: Abrir el fichero de indice y validar tamanio y cabecera */
    fichero = fopen(indexName, "rb");

    if (fichero == NULL) {
        fprintf(stderr, "Error al abrir el indice.\n");
        errno = EIO;
        return false;
    }

    if (fseek(fichero, 0, SEEK_END) != 0) {
        fclose(fichero);
        errno = EIO;
        return false;
    }

    tam = ftell(fichero);

    if (tam < INDEX_HEADER_SIZE || tam > INT_MAX ||
        (tam - INDEX_HEADER_SIZE) % sizeof(Node) != 0) {
        fprintf(stderr, "El fichero de indice no es valido.\n");
        fclose(fichero);
        errno = EIO;
        return false;
    }

    numeroNodos = (tam - INDEX_HEADER_SIZE) / sizeof(Node);

    if (fseek(fichero, 0, SEEK_SET) != 0 ||
        fread(&actual, sizeof(int), 1, fichero) != 1) {
        fclose(fichero);
        errno = EIO;
        return false;
    }

    /* Paso 3: Descender por el ABB comparando claves de 4 bytes */
    while (actual != -1) {
        if (actual < 0 || actual >= numeroNodos ||
            ++pasos > numeroNodos ||
            fseek(fichero, INDEX_HEADER_SIZE +
                  (long)actual * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fprintf(stderr, "Error al buscar en el indice.\n");
            fclose(fichero);
            errno = EIO;
            return false;
        }

        comparacion = memcmp(book_id, nodo.book_id, PK_SIZE);

        /* Clave encontrada: devolver offset de datos */
        if (comparacion == 0) {
            *nodeIDOrDataOffset = nodo.offset;

            if (fclose(fichero) != 0) {
                errno = EIO;
                return false;
            }

            errno = 0;
            return true;
        }

        /* Guardar el ultimo nodo visitado como posible padre de insercion */
        *nodeIDOrDataOffset = actual;

        if (comparacion < 0) {
            actual = nodo.left;
        } else {
            actual = nodo.right;
        }
    }

    /* Paso 4: Clave no encontrada; cerrar fichero y devolver false */
    if (fclose(fichero) != 0) {
        errno = EIO;
        return false;
    }

    errno = 0;
    return false;
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Inserta un nuevo nodo (book_id, bookOffset) en el fichero de
 * indice manteniendo el orden de ABB. Reutiliza el primer nodo
 * de la lista de borrados si existe; en caso contrario, lo aniade
 * al final del fichero.
 */
bool addIndexEntry(char *book_id, int bookOffset, const char *indexName) {
    FILE *fichero;
    Node nodo;
    int raiz, borrado, actual, padre = -1, nuevo;
    int siguiente = -1, comparacion;
    long tam, numeroNodos, pasos = 0, enlace = 0;

    /* Paso 1: Validar argumentos */
    if (book_id == NULL || indexName == NULL ||
        bookOffset < DATA_HEADER_SIZE) {
        return false;
    }

    /* Paso 2: Abrir el indice en lectura/escritura y leer la cabecera */
    fichero = fopen(indexName, "rb+");

    if (fichero == NULL) {
        fprintf(stderr, "Error al abrir el indice.\n");
        return false;
    }

    if (fseek(fichero, 0, SEEK_END) != 0) {
        fclose(fichero);
        return false;
    }

    tam = ftell(fichero);

    if (tam < INDEX_HEADER_SIZE || tam > INT_MAX ||
        (tam - INDEX_HEADER_SIZE) % sizeof(Node) != 0) {
        fprintf(stderr, "El fichero de indice no es valido.\n");
        fclose(fichero);
        return false;
    }

    numeroNodos = (tam - INDEX_HEADER_SIZE) / sizeof(Node);

    if (fseek(fichero, 0, SEEK_SET) != 0 ||
        fread(&raiz, sizeof(int), 1, fichero) != 1 ||
        fread(&borrado, sizeof(int), 1, fichero) != 1 ||
        raiz < -1 || raiz >= numeroNodos ||
        borrado < -1 || borrado >= numeroNodos) {
        fclose(fichero);
        return false;
    }

    /* Paso 3: Buscar el punto de insercion y comprobar que no exista duplicado.
     * La variable 'enlace' guarda el offset exacto del puntero que habra que
     * actualizar (0 para la raiz, o el campo left/right del padre). */
    actual = raiz;

    while (actual != -1) {
        if (actual < 0 || actual >= numeroNodos ||
            ++pasos > numeroNodos ||
            fseek(fichero, INDEX_HEADER_SIZE +
                  (long)actual * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fprintf(stderr, "Error al recorrer el indice.\n");
            fclose(fichero);
            return false;
        }

        comparacion = memcmp(book_id, nodo.book_id, PK_SIZE);

        if (comparacion == 0) {
            fprintf(stderr, "La clave ya existe.\n");
            fclose(fichero);
            return false;
        }

        padre = actual;
        enlace = INDEX_HEADER_SIZE + (long)padre * sizeof(Node) + PK_SIZE;

        if (comparacion < 0) {
            actual = nodo.left;
        } else {
            actual = nodo.right;
            enlace += sizeof(int);
        }
    }

    /* Paso 4: Determinar el ID del nuevo nodo (reutilizar borrado o al final) */
    nuevo = (int)numeroNodos;

    if (borrado != -1) {
        nuevo = borrado;

        if (fseek(fichero, INDEX_HEADER_SIZE +
                  (long)borrado * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fclose(fichero);
            return false;
        }

        /* En un nodo borrado, el campo left enlaza con el siguiente borrado */
        siguiente = nodo.left;

        if (siguiente < -1 || siguiente >= numeroNodos ||
            siguiente == borrado) {
            fclose(fichero);
            return false;
        }
    } else if (tam > INT_MAX - (long)sizeof(Node)) {
        fclose(fichero);
        return false;
    }

    /* Paso 5: Preparar el nuevo nodo, escribirlo en disco y enlazarlo al padre
     * (o a la cabecera como nueva raiz si el arbol estaba vacio) */
    memcpy(nodo.book_id, book_id, PK_SIZE);
    nodo.left = -1;
    nodo.right = -1;
    nodo.parent = padre;
    nodo.offset = bookOffset;

    if (fseek(fichero, INDEX_HEADER_SIZE +
              (long)nuevo * sizeof(Node), SEEK_SET) != 0 ||
        fwrite(&nodo, sizeof(Node), 1, fichero) != 1 ||
        fseek(fichero, enlace, SEEK_SET) != 0 ||
        fwrite(&nuevo, sizeof(int), 1, fichero) != 1) {
        fclose(fichero);
        return false;
    }

    /* Paso 6: Si reutilizamos un nodo borrado, actualizar cabecera de borrados */
    if (borrado != -1) {
        if (fseek(fichero, sizeof(int), SEEK_SET) != 0 ||
            fwrite(&siguiente, sizeof(int), 1, fichero) != 1) {
            fclose(fichero);
            return false;
        }
    }

    return fclose(fichero) == 0;
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Inserta un libro en el fichero de datos (.dat) y actualiza el
 * indice (.idx). Comprueba duplicados con findKey, busca un hueco
 * borrado suficiente (partiendolo si sobra espacio para otro hueco)
 * o aniade al final, escribe los campos binarios y llama a
 * addIndexEntry.
 */
bool addTableEntry(Book *book, const char *tableName,
                   const char *indexName) {
    FILE *fichero;
    int resultado, actual, anterior = -1, siguiente = -1;
    int capacidad = 0, longitud, resto, nuevoBorrado, offset;
    long tam, posicion, pasos = 0;

    /* Paso 1: Validar los datos del libro y los nombres de fichero */
    if (book == NULL || tableName == NULL || indexName == NULL ||
        book->title == NULL ||
        book->title_len > INT_MAX - PK_SIZE - sizeof(int)) {
        fprintf(stderr, "Los datos del libro no son validos.\n");
        return false;
    }

    /* Paso 2: Comprobar con findKey que la clave primaria no este repetida */
    errno = 0;

    if (findKey(book->book_id, indexName, &resultado)) {
        fprintf(stderr, "La clave ya existe.\n");
        return false;
    }

    if (errno != 0) {
        return false;
    }

    /* Paso 3: Abrir el fichero .dat y leer el inicio de la lista de borrados */
    longitud = (int)book->title_len;
    fichero = fopen(tableName, "rb+");

    if (fichero == NULL) {
        fprintf(stderr, "Error al abrir la tabla.\n");
        return false;
    }

    if (fseek(fichero, 0, SEEK_END) != 0 ||
        (tam = ftell(fichero)) < DATA_HEADER_SIZE || tam > INT_MAX ||
        fseek(fichero, 0, SEEK_SET) != 0 ||
        fread(&actual, sizeof(int), 1, fichero) != 1) {
        fprintf(stderr, "Error al leer la tabla.\n");
        fclose(fichero);
        return false;
    }

    /* Paso 4: Recorrer la cadena de registros borrados buscando el primer
     * hueco con capacidad >= longitud del titulo */
    while (actual != -1) {
        if (++pasos > tam / (2L * (long)sizeof(int)) ||
            actual < DATA_HEADER_SIZE ||
            (long)actual + 2L * sizeof(int) > (unsigned long)tam ||
            fseek(fichero, actual, SEEK_SET) != 0 ||
            fread(&siguiente, sizeof(int), 1, fichero) != 1 ||
            fread(&capacidad, sizeof(int), 1, fichero) != 1 ||
            capacidad < 0 ||
            (long)actual + 2L * sizeof(int) + capacidad > (unsigned long)tam ||
            (siguiente != -1 &&
             (siguiente < DATA_HEADER_SIZE || siguiente == actual ||
              (long)siguiente + 2L * sizeof(int) > (unsigned long)tam))) {
            fprintf(stderr, "La lista de registros borrados no es valida.\n");
            fclose(fichero);
            return false;
        }

        if (capacidad >= longitud) {
            break;
        }

        anterior = actual;
        actual = siguiente;
    }

    /* Paso 5: Elegir el offset donde escribir el nuevo registro */
    if (actual == -1) {
        /* Ningun hueco sirve (o no hay borrados): insertar al final */
        if (tam + PK_SIZE + sizeof(int) + longitud > INT_MAX) {
            fprintf(stderr, "El fichero es demasiado grande.\n");
            fclose(fichero);
            return false;
        }

        offset = (int)tam;
    } else {
        /* Reutilizar el hueco encontrado */
        offset = actual;
        resto = capacidad - longitud;
        nuevoBorrado = siguiente;

        /* Si sobran al menos 8 bytes (puntero + capacidad), crear un hueco
         * residual a continuacion del nuevo registro */
        if (resto >= (int)(2 * sizeof(int))) {
            nuevoBorrado = offset + PK_SIZE + (int)sizeof(int) + longitud;
            resto -= 2 * sizeof(int);

            if (fseek(fichero, nuevoBorrado, SEEK_SET) != 0 ||
                fwrite(&siguiente, sizeof(int), 1, fichero) != 1 ||
                fwrite(&resto, sizeof(int), 1, fichero) != 1) {
                fprintf(stderr, "Error al guardar el hueco restante.\n");
                fclose(fichero);
                return false;
            }
        }

        /* Actualizar el puntero de la cabecera (si era el primero) o del
         * registro borrado anterior */
        if (anterior == -1) {
            posicion = 0;
        } else {
            posicion = anterior;
        }

        if (fseek(fichero, posicion, SEEK_SET) != 0 ||
            fwrite(&nuevoBorrado, sizeof(int), 1, fichero) != 1) {
            fprintf(stderr, "Error al actualizar la lista de borrados.\n");
            fclose(fichero);
            return false;
        }
    }

    /* Paso 6: Escribir el libro en binario (clave 4B, longitud 4B, titulo) */
    if (fseek(fichero, offset, SEEK_SET) != 0 ||
        fwrite(book->book_id, PK_SIZE, 1, fichero) != 1 ||
        fwrite(&longitud, sizeof(int), 1, fichero) != 1 ||
        (longitud > 0 &&
         fwrite(book->title, 1, longitud, fichero) != (size_t)longitud)) {
        fprintf(stderr, "Error al escribir el libro.\n");
        fclose(fichero);
        return false;
    }

    if (fclose(fichero) != 0) {
        fprintf(stderr, "Error al cerrar la tabla.\n");
        return false;
    }

    /* Paso 7: Actualizar el fichero de indice con la nueva clave y su offset */
    return addIndexEntry(book->book_id, offset, indexName);
}