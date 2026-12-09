/*
 * Fichero: main.c
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Interfaz de usuario por consola para gestionar tablas e indices
 * mediante los comandos use, insert, print y exit.
 */

#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Muestra un mensaje por pantalla, lee una linea de stdin sin
 * desbordar el buffer, elimina el salto de linea final (\n / \r\n)
 * y descarta el resto de la entrada si excede la capacidad.
 * Devuelve 1 si lee correctamente, 0 en EOF y -1 si se excedio.
 */
static int leerLinea(const char *mensaje, char *texto, int capacidad) {
    char *salto;
    int caracter;

    /* Paso 1: Mostrar prompt y leer de entrada estandar */
    printf("%s", mensaje);

    if (fgets(texto, capacidad, stdin) == NULL) {
        return 0;
    }

    /* Paso 2: Localizar y eliminar el salto de linea (y \r si viene de Windows) */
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

    /* Paso 3: Si la linea era mas larga que el buffer, vaciar hasta el \n */
    while ((caracter = getchar()) != '\n' && caracter != EOF) {
    }

    fprintf(stderr, "Error: la entrada es demasiado larga.\n");
    return -1;
}

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Valida que una clave primaria tenga exactamente PK_SIZE (4)
 * caracteres y que todos sean alfanumericos.
 */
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

/*
 * Autores: Alejandro Dominguez y Sergio Romera
 * Descripcion: Bucle principal del menu interactivo. Interpreta los comandos
 * use, insert, print y exit, valida las entradas del usuario y
 * delega las operaciones sobre disco en las funciones de utils.c.
 */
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

    /* Desactivar buffering de stdout para mostrar prompts inmediatamente */
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Tablas e indices\n");

    /* Bucle principal de lectura y ejecucion de comandos */
    while (1) {
        printf("\nuse | insert | print | exit\n");
        lectura = leerLinea("Comando > ", comando, sizeof(comando));

        if (lectura == 0) {
            break;
        }

        if (lectura < 0) {
            continue;
        }

        /* Comando exit: finalizar la aplicacion */
        if (strcmp(comando, "exit") == 0) {
            break;

        /* Comando use: seleccionar o crear una tabla y su indice asociado */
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

        /* Comando insert: validar clave y titulo ASCII e insertar en disco */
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

            /* Comprobar que todos los caracteres del titulo sean ASCII */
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

        /* Comando print: pedir profundidad y mostrar el arbol de indice */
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