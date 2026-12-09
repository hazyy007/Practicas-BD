/* Autor: Sergio Romera y Alejandro Dominguez
 * Tests no triviales para la funcion addTableEntry:
 * insercion basica y formato binario, clave duplicada,
 * reutilizacion de huecos borrados (con y sin particion),
 * hueco insuficiente y prueba de volumen con 2000 registros.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "utils.h"

static void escribirHueco(const char *tableName, int offset, int siguiente, int capacidad) {
    FILE *fp = fopen(tableName, "rb+");
    assert(fp != NULL);
    assert(fseek(fp, offset, SEEK_SET) == 0);
    assert(fwrite(&siguiente, sizeof(int), 1, fp) == 1);
    assert(fwrite(&capacidad, sizeof(int), 1, fp) == 1);
    fclose(fp);
}

void checkAddTableEntry(void) {
    const char *tName = "testAddTable.dat";
    const char *iName = "testAddTable.idx";
    Book b;
    FILE *fp;
    int offset = -1, len = 0, head = -1, sig = -1, cap = -1, i;
    char keyBuf[PK_SIZE], titleBuf[64], keyGen[5], titleGen[32];

    remove(tName);
    remove(iName);
    assert(createTable(tName));

    /* 1. Insercion en tabla vacia y verificacion binaria en .dat */
    memcpy(b.book_id, "LIB1", PK_SIZE);
    b.title = "El Quijote";
    b.title_len = strlen(b.title);
    assert(addTableEntry(&b, tName, iName));
    assert(findKey("LIB1", iName, &offset) && offset == DATA_HEADER_SIZE);

    fp = fopen(tName, "rb");
    assert(fp != NULL);
    assert(fseek(fp, DATA_HEADER_SIZE, SEEK_SET) == 0);
    assert(fread(keyBuf, 1, PK_SIZE, fp) == PK_SIZE);
    assert(fread(&len, sizeof(int), 1, fp) == 1);
    assert(fread(titleBuf, 1, len, fp) == (size_t)len);
    fclose(fp);
    assert(memcmp(keyBuf, "LIB1", PK_SIZE) == 0);
    assert(len == 10 && memcmp(titleBuf, "El Quijote", 10) == 0);

    /* 2. Rechazo de clave duplicada */
    assert(!addTableEntry(&b, tName, iName));

    /* 3. Reutilizacion de hueco borrado CON particion (capacidad 30, titulo 10) */
    remove(tName);
    remove(iName);
    assert(createTable(tName));
    fp = fopen(tName, "rb+");
    assert(fp != NULL);
    head = 4;
    assert(fwrite(&head, sizeof(int), 1, fp) == 1);
    sig = -1; cap = 30;
    assert(fwrite(&sig, sizeof(int), 1, fp) == 1);
    assert(fwrite(&cap, sizeof(int), 1, fp) == 1);
    memset(titleBuf, 'X', 30);
    assert(fwrite(titleBuf, 1, 30, fp) == 30);
    fclose(fp);

    memcpy(b.book_id, "HUE1", PK_SIZE);
    b.title = "DiezLetras";
    b.title_len = 10;
    assert(addTableEntry(&b, tName, iName));
    assert(findKey("HUE1", iName, &offset) && offset == 4);

    fp = fopen(tName, "rb");
    assert(fp != NULL);
    assert(fread(&head, sizeof(int), 1, fp) == 1);
    assert(head == 4 + PK_SIZE + (int)sizeof(int) + 10); /* 22 */
    assert(fseek(fp, head, SEEK_SET) == 0);
    assert(fread(&sig, sizeof(int), 1, fp) == 1);
    assert(fread(&cap, sizeof(int), 1, fp) == 1);
    fclose(fp);
    assert(sig == -1 && cap == 30 - 10 - 2 * (int)sizeof(int)); /* 12 */

    /* 4. Hueco demasiado pequeño: debe ir al final y mantener cabecera */
    memcpy(b.book_id, "GRA1", PK_SIZE);
    b.title = "Titulo mucho mas largo que doce bytes";
    b.title_len = strlen(b.title);
    assert(addTableEntry(&b, tName, iName));
    assert(findKey("GRA1", iName, &offset) && offset == 4 + 8 + 30);

    /* 5. Reutilizacion SIN particion (resto < 8): cabecera vuelve a -1 */
    memcpy(b.book_id, "AJU1", PK_SIZE);
    b.title = "NueveByte";
    b.title_len = 9;
    assert(addTableEntry(&b, tName, iName));
    assert(findKey("AJU1", iName, &offset) && offset == 22);
    fp = fopen(tName, "rb");
    assert(fread(&head, sizeof(int), 1, fp) == 1);
    fclose(fp);
    assert(head == -1);

    /* 6. Prueba de volumen: 2000 registros */
    remove(tName);
    remove(iName);
    assert(createTable(tName));
    for (i = 0; i < 2000; i++) {
        int code = (i * 7919) % 10000; /* orden pseudoaleatorio sin colision */
        sprintf(keyGen, "%04d", code);
        sprintf(titleGen, "Libro_%04d", code);
        memcpy(b.book_id, keyGen, PK_SIZE);
        b.title = titleGen;
        b.title_len = strlen(titleGen);
        assert(addTableEntry(&b, tName, iName));
    }
    for (i = 0; i < 2000; i++) {
        int code = (i * 7919) % 10000;
        sprintf(keyGen, "%04d", code);
        assert(findKey(keyGen, iName, &offset));
    }

    (void)escribirHueco;
    remove(tName);
    remove(iName);
    printf("* checkAddTableEntry: OK\n");
}