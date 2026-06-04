#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include <complex.h>
#include "qsim_types.h"

// Struttura che tiene i dati relativi allo stato iniziale
typedef struct {
    int nqubits;            // numero di qubit
    int dim;                // dimensione del vettore di stato (2^nqubits)
    double complex *state;  // vettore di stato iniziale (array di double complex, dim elementi)
} InitArgs;

// Struttura che rappresenta una porta
typedef struct {
    char *name;   // nome della porta
    Matrix mat;   // matrice associata
} MatrixArgs;

// Struttura che tiene i dati relativi al circuito da eseguire, contiene le matrici definite e la sequenza di quest'ultime da usare
typedef struct {
    MatrixArgs *defs;   // array delle porte definite con #define
    size_t def_count;  // numero di porte definite con #define
    char **gate_names; // nomi delle porte(in ordine) da usare (contenute in #circ)
    size_t gate_count; // numero delle porte da usare (contenute in #circ)
    int measure; // numero di misurazioni (0 = nessuna misura)
} CircArgs;

/* parse_init_file: legge il file init.q e popola InitArgs.
 *   path: percorso del file init
 *   out:  struct da riempire
 *   ritorno: 0 = successo, -1 = errore */
int parse_init_file(const char *path, InitArgs *out);

/* parse_circuit_file: legge il file circ.q e popola CircArgs.
 *   path: percorso del file circuit
 *   dim:  dimensione delle matrici (2^nqubits)
 *   out:  struct da riempire
 *   ritorno: 0 = successo, -1 = errore */
int parse_circuit_file(const char *path, int dim, CircArgs *out);

/* free_init_args: dealloca la memoria interna di InitArgs (non la struct stessa). */
void free_init_args(InitArgs *spec);

/* free_circ_args: dealloca la memoria interna di CircArgs (non la struct stessa). */
void free_circ_args(CircArgs *spec);

#endif