/*
 * parser.c — Lettura e interpretazione dei file di input
 *
 * Legge due formati di file:
 *   - init.q:  specifica il numero di qubit e lo stato iniziale
 *   - circ.q:  specifica le definizioni delle porte (#define)
 *              e la sequenza del circuito (#circ) con eventuale misura
*/

#include "parser.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LENGHT_MATRIX_NAME 128  /* lunghezza massima del nome di una porta */

/*
parse_next_complex: trova e legge un numero complesso da una stringa
input: **ptr -> puntatore alla stringa da cui leggere (viene aggiornato alla posizione dopo il numero)
output: il numero complesso letto
*/
// Statica perché è una funzione di utilità locale a questo file.
static double complex parse_next_complex(char **ptr) {
    char *p = *ptr;

    // Salta spazi e separatori: spazi, parentesi, virgole
    while (*p && (isspace((unsigned char)*p) || *p == '['
           || *p == ']' || *p == '(' || *p == ')' || *p == ','))
        p++;
    // Se siamo alla fine della stringa, ritorna 0
    if (!*p) {
        return 0;
    } 

    // Leggo la parte reale con strtod (si ferma al primo carattere non numerico, ovvero +/-)
    char *next;
    double re = strtod(p, &next);
    p = next;

    // Salto eventuali spazi dopo la parte reale
    while (*p && isspace((unsigned char)*p)) 
        p++;

    double im = 0.0;

    // Se il prossimo carattere è '+' o '-', abbiamo una parte immaginaria da leggere, mi salvo il segno
    if (*p == '+' || *p == '-') {
        char sign = *p;
        p++;

        // Salto eventuali spazi dopo il segno
        while (*p && isspace((unsigned char)*p)) p++;

        // Leggo la parte immaginaria che inizia con i
        if (*p == 'i') {
            p++;
            im = strtod(p, &next);
            if (sign == '-') im = -im;
            p = next;
        } else {
            p--;  /* non era un immaginario; riavvolge */
        }
    }

    *ptr = p;
    return re + im * I;
}

/*
parse_init_file: legge il file init.q e popola InitArgs.
input: path -> percorso del file init
       out  -> struct da riempire
ritorno: 0 = successo, -1 = errore
*/
int parse_init_file(const char *path, InitArgs *out) {
    // Apertura file
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;

    /*
    - Leggo la dimensione del file 
    - Alloco, riempio un buffer e lo termino con \0
    */     
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    rewind(fp);
    char *buf = malloc(size + 1);
    size_t rd = fread(buf, 1, size, fp);
    (void)rd;
    buf[size] = '\0';
    fclose(fp);

    // Cerco la stringa "#qubits" e leggo il numero di qubit
    char *p = strstr(buf, "#qubits");
    if (!p) { 
        free(buf); return -1;
    }
    p += 7; 

    // Converte il numero di qubit e calcolo la dimensione del vettore di stato (2^nqubits)
    out->nqubits = atoi(p);
    if (out->nqubits <= 0) { 
        free(buf); return -1; 
    }
    out->dim = 1 << out->nqubits;

    // Alloco il vettore di stato
    out->state = calloc(out->dim, sizeof(double complex));
    if (out->state == NULL) { free(buf); return -1; }

    // Cerca la stringa "#init" e legge i numeri complessi, saltando spazi e separatori (dentro func parse_next_complex)
    p = strstr(buf, "#init");
    if (!p) { 
        free(buf);
        return -1;
    }
    p += 5;
    for (int i = 0; i < out->dim; i++)
        out->state[i] = parse_next_complex(&p);

    free(buf);
    return 0;
}

/*
parse_circuit_file: legge il file circ.q e popola CircArgs.
input: path -> percorso del file circuit
       dim  -> dimensione delle matrici (2^nqubits)
       out  -> struct da riempire
ritorno: 0 = successo, -1 = errore
*/
int parse_circuit_file(const char *path, int dim, CircArgs *out) {
    // Apertura file
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;

    /*
    - Leggo la dimensione del file 
    - Alloco, riempio un buffer e lo termino con \0
    */       
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    rewind(fp);
    char *buf = malloc(size + 1);
    size_t rd = fread(buf, 1, size, fp);
    (void)rd;
    buf[size] = '\0';
    fclose(fp);

    // Inizializza la struct di output
    out->defs = NULL;
    out->def_count = 0;
    out->gate_names = NULL;
    out->gate_count = 0;
    out->measure = 0;

    // Cerco la stringa "#define"
    char *p = buf;
    while ((p = strstr(p, "#define")) != NULL) {
        p += 7;  /* salta "#define" */

        // Salta eventuali spazi dopo "#define"
        while (isspace((unsigned char)*p)) p++;

        // Leggo il nome della porta fino al primo spazio o parentesi, lo assegno a name e termino con \0
        char name[LENGHT_MATRIX_NAME];
        int ni = 0;
        while (!isspace((unsigned char)*p) && *p != '[') {
            name[ni] = *p;
            ni++;
            p++;
        }
        name[ni] = '\0';

        // Espando l'array delle matrici definite
        out->defs = realloc(out->defs, (out->def_count + 1) * sizeof(MatrixArgs));
        // Assegno il nome e la dimensione della matrice
        out->defs[out->def_count].name = strdup(name);
        out->defs[out->def_count].mat.dim = dim;
        // Alloco l'array dei dati della matrice
        out->defs[out->def_count].mat.data = malloc(dim * dim * sizeof(double complex));
        
        // Cerco la parentesi che apre i dati della matrice
        p = strchr(p, '[');
        if (p) p++;

        // Leggo i numeri complessi della matrice, saltando spazi e separatori (dentro func parse_next_complex) e popolo l'array dei dati
        for (int i = 0; i < dim * dim; i++)
            out->defs[out->def_count].mat.data[i] = parse_next_complex(&p);

        // Incrementa il contatore delle definizioni
        out->def_count++;
    }

    // Cerco la stringa "#circ"
    p = strstr(buf, "#circ");
    if (p) {
        p += 5;
        char name[LENGHT_MATRIX_NAME];
        int offset;

        // Leggo i token dopo "#circ" fino alla fine della riga o alla parola chiave "measure"
        while (sscanf(p, "%127s%n", name, &offset) != -1) {
            p += offset;

            // Se trova la parola chiave "measure", legge il numero di misurazioni
            if (strcmp(name, "measure") == 0) {
                if (sscanf(p, "%d%n", &out->measure, &offset) == 1)
                    p += offset;
                break;
            } else {
                // Altrimenti, è un nome di una Matrice da usare, lo aggiungo all'array dei nomi delle Matrici da usare
                out->gate_names = realloc(out->gate_names, (out->gate_count + 1) * sizeof(char *));
                out->gate_names[out->gate_count++] = strdup(name);
            }
        }
    }

    free(buf);
    return 0;
}

/* free_init_args: dealloca la memoria interna di InitArgs.
 *   spec: puntatore alla struct da deallocare
 *   output: nessuno */
void free_init_args(InitArgs *spec) {
    if (spec->state) free(spec->state);
}

/* free_circ_args: dealloca la memoria interna di CircArgs.
 *   spec: puntatore alla struct da deallocare
 *   output: nessuno */
void free_circ_args(CircArgs *spec) {
    for (size_t i = 0; i < spec->def_count; i++) {
        free(spec->defs[i].name);
        free(spec->defs[i].mat.data);
    }
    free(spec->defs);
    for (size_t i = 0; i < spec->gate_count; i++)
        free(spec->gate_names[i]);
    free(spec->gate_names);
}