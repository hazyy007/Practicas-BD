#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

/* Lee una linea y descarta lo que sobra si es demasiado larga. */
static int leerLinea(const char *mensaje, char *texto, int capacidad) {
    char *salto;
    int caracter;

    printf("%s", mensaje);

    if (fgets(texto, capacidad, stdin) == NULL) {
        return 0;
    }

    salto = strchr(texto, '\n');

    if (salto != NULL) {
        *salto = '\0';

        if (salto > texto && salto[-1] == '\r') {
            salto[-1] = '\0';
        }

        return 1;
    }

    if (feof(stdin)) {
        return 1;
    }

    while ((caracter = getchar()) != '\n' && caracter != EOF) {
    }

    fprintf(stderr, "Error: la entrada es demasiado larga.\n");
    return -1;
}

/* Comprueba que la clave tenga cuatro letras o numeros. */
static bool claveValida(const char *clave) {
    int i;

    if (strlen(clave) != PK_SIZE) {
        return false;
    }

    for (i = 0; i < PK_SIZE; i++) {
        if (!isalnum((unsigned char)clave[i])) {
            return false;
        }
    }

    return true;
}

/* Lee los comandos y llama a las funciones de utils.c. */
int main(void) {
    char comando[32];
    char tabla[256] = "";
    char indice[261];
    char nombre[256];
    char clave[64];
    char titulo[1024];
    char profundidad[32];
    char *fin;
    Book libro;
    unsigned long nivel;
    size_t i;
    int lectura;
    bool ascii;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Tablas e indices\n");

    while (1) {
        printf("\nuse | insert | print | exit\n");
        lectura = leerLinea("Comando > ", comando, sizeof(comando));

        if (lectura == 0) {
            break;
        }

        if (lectura < 0) {
            continue;
        }

        if (strcmp(comando, "exit") == 0) {
            break;

        } else if (strcmp(comando, "use") == 0) {
            lectura = leerLinea("Tabla (.dat) > ", nombre, sizeof(nombre));

            if (lectura == 0) {
                break;
            }

            if (lectura < 0) {
                continue;
            }

            if (nombre[0] == '\0') {
                fprintf(stderr, "Error: escribe el nombre de la tabla.\n");
                continue;
            }

            if (createTable(nombre)) {
                strcpy(tabla, nombre);
                replaceExtensionByIdx(tabla, indice);
                printf("Tabla seleccionada: %s\n", tabla);
            } else {
                fprintf(stderr, "No se pudo seleccionar la tabla.\n");
            }

        } else if (strcmp(comando, "insert") == 0) {
            if (tabla[0] == '\0') {
                fprintf(stderr, "Error: selecciona una tabla con use.\n");
                continue;
            }

            lectura = leerLinea("Clave (4 letras o numeros) > ",
                                clave, sizeof(clave));

            if (lectura == 0) {
                break;
            }

            if (lectura < 0) {
                continue;
            }

            if (!claveValida(clave)) {
                fprintf(stderr, "Error: la clave debe tener 4 letras o numeros.\n");
                continue;
            }

            lectura = leerLinea("Titulo (ASCII) > ", titulo, sizeof(titulo));

            if (lectura == 0) {
                break;
            }

            if (lectura < 0) {
                continue;
            }

            ascii = true;

            for (i = 0; titulo[i] != '\0'; i++) {
                if ((unsigned char)titulo[i] > 127) {
                    ascii = false;
                }
            }

            if (!ascii) {
                fprintf(stderr, "Error: usa un titulo sin tildes ni enie.\n");
                continue;
            }

            memcpy(libro.book_id, clave, PK_SIZE);
            libro.title_len = strlen(titulo);
            libro.title = titulo;

            if (addTableEntry(&libro, tabla, indice)) {
                printf("Libro insertado.\n");
            } else {
                fprintf(stderr, "No se pudo insertar el libro.\n");
            }

        } else if (strcmp(comando, "print") == 0) {
            if (tabla[0] == '\0') {
                fprintf(stderr, "Error: selecciona una tabla con use.\n");
                continue;
            }

            lectura = leerLinea("Profundidad (0 = solo raiz) > ",
                                profundidad, sizeof(profundidad));

            if (lectura == 0) {
                break;
            }

            if (lectura < 0) {
                continue;
            }

            errno = 0;
            nivel = strtoul(profundidad, &fin, 10);

            if (!isdigit((unsigned char)profundidad[0]) ||
                *fin != '\0' || errno != 0 || nivel > INT_MAX) {
                fprintf(stderr, "Error: indica una profundidad entera no negativa.\n");
                continue;
            }

            printTree((size_t)nivel, indice);

        } else {
            fprintf(stderr, "Error: usa use, insert, print o exit.\n");
        }
    }

    printf("Fin del programa.\n");
    return 0;
}