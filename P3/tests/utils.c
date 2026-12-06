#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include "utils.h"

int no_deleted_registers = NO_DELETED_REGISTERS;

void replaceExtensionByIdx(const char *fileName, char *indexName) {
    char *dot = NULL;

    if (fileName == NULL || indexName == NULL) {
        return;
    }

    strcpy(indexName, fileName);
    dot = strrchr(indexName, '.');

    if (dot != NULL) {
        strcpy(dot, ".idx");
    } else {
        strcat(indexName, ".idx");
    }
}

bool createIndex(const char *indexName) {
    FILE *fp = NULL;
    int raiz, borrado;
    long tam, numeroNodos;

    if (indexName == NULL) {
        return false;
    }

    fp = fopen(indexName, "rb");

    if (fp != NULL) {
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

    if (errno != ENOENT) {
        fprintf(stderr, "Error al abrir el indice.\n");
        return false;
    }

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

bool createTable(const char *tableName) {
    FILE *fp = NULL;
    char *indexName = NULL;
    bool res = false;

    if (tableName == NULL) {
        return false;
    }

    fp = fopen(tableName, "rb");

    if (fp != NULL) {
        if (fclose(fp) != 0) {
            return false;
        }
    } else {
        if (errno != ENOENT) {
            fprintf(stderr, "Error al abrir la tabla.\n");
            return false;
        }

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

    
    indexName = (char *)malloc(strlen(tableName) + 5);

    if (indexName == NULL) {
        return false;
    }

    replaceExtensionByIdx(tableName, indexName);
    res = createIndex(indexName);

    free(indexName);
    return res;
}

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

    if (fseek(fichero, 0, SEEK_SET) != 0 ||
        fread(&raiz, sizeof(int), 1, fichero) != 1) {
        fclose(fichero);
        return;
    }

    actual = raiz;

    while (actual != -1) {
        if (actual < 0 || actual >= numeroNodos ||
            ++pasos > 3 * numeroNodos) {
            fprintf(stderr, "Los enlaces del indice no son validos.\n");
            fclose(fichero);
            return;
        }

        if (fseek(fichero, INDEX_HEADER_SIZE +
                  (long)actual * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fprintf(stderr, "Error al leer un nodo.\n");
            fclose(fichero);
            return;
        }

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

        siguiente = nodo.parent;

        if (anterior == nodo.parent) {
            for (i = 0; i < profundidad; i++) {
                printf("    ");
            }

            if (profundidad != 0) {
                printf("%c ", lado);
            }

            printf("%.*s (%d): %d\n",
                   PK_SIZE, nodo.book_id, actual, nodo.offset);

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
            if (profundidad < level && nodo.right != -1) {
                siguiente = nodo.right;
                lado = 'r';
            }
        } else if (anterior != nodo.right) {
            fprintf(stderr, "El enlace al padre no es valido.\n");
            fclose(fichero);
            return;
        }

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

bool findKey(const char *book_id, const char *indexName,
             int *nodeIDOrDataOffset) {
    FILE *fichero;
    Node nodo;
    int actual, comparacion;
    long tam, numeroNodos, pasos = 0;

    errno = 0;

    if (book_id == NULL || indexName == NULL ||
        nodeIDOrDataOffset == NULL) {
        errno = EIO;
        return false;
    }

    *nodeIDOrDataOffset = -1;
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

        if (comparacion == 0) {
            *nodeIDOrDataOffset = nodo.offset;

            if (fclose(fichero) != 0) {
                errno = EIO;
                return false;
            }

            errno = 0;
            return true;
        }

        *nodeIDOrDataOffset = actual;

        if (comparacion < 0) {
            actual = nodo.left;
        } else {
            actual = nodo.right;
        }
    }

    if (fclose(fichero) != 0) {
        errno = EIO;
        return false;
    }

    errno = 0;
    return false;
}

bool addIndexEntry(char *book_id, int bookOffset, const char *indexName) {
    FILE *fichero;
    Node nodo;
    int raiz, borrado, actual, padre = -1, nuevo;
    int siguiente = -1, comparacion;
    long tam, numeroNodos, pasos = 0, enlace = 0;

    if (book_id == NULL || indexName == NULL ||
        bookOffset < DATA_HEADER_SIZE) {
        return false;
    }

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

    nuevo = (int)numeroNodos;

    if (borrado != -1) {
        nuevo = borrado;

        if (fseek(fichero, INDEX_HEADER_SIZE +
                  (long)borrado * sizeof(Node), SEEK_SET) != 0 ||
            fread(&nodo, sizeof(Node), 1, fichero) != 1) {
            fclose(fichero);
            return false;
        }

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

    if (borrado != -1) {
        if (fseek(fichero, sizeof(int), SEEK_SET) != 0 ||
            fwrite(&siguiente, sizeof(int), 1, fichero) != 1) {
            fclose(fichero);
            return false;
        }
    }

    return fclose(fichero) == 0;
}

bool addTableEntry(Book *book, const char *tableName,
                   const char *indexName) {
    FILE *fichero;
    int resultado, actual, anterior = -1, siguiente = -1;
    int capacidad = 0, longitud, resto, nuevoBorrado, offset;
    long tam, posicion, pasos = 0;

    if (book == NULL || tableName == NULL || indexName == NULL ||
        book->title == NULL ||
        book->title_len > INT_MAX - PK_SIZE - sizeof(int)) {
        fprintf(stderr, "Los datos del libro no son validos.\n");
        return false;
    }

    errno = 0;

    if (findKey(book->book_id, indexName, &resultado)) {
        fprintf(stderr, "La clave ya existe.\n");
        return false;
    }

    if (errno != 0) {
        return false;
    }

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

    if (actual == -1) {
        if (tam + PK_SIZE + sizeof(int) + longitud > INT_MAX) {
            fprintf(stderr, "El fichero es demasiado grande.\n");
            fclose(fichero);
            return false;
        }

        offset = (int)tam;
    } else {
        offset = actual;
        resto = capacidad - longitud;
        nuevoBorrado = siguiente;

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

    return addIndexEntry(book->book_id, offset, indexName);
}