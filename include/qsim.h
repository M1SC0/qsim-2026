#ifndef QSIM_H
#define QSIM_H

#include <stddef.h>
#include <complex.h>
#include "qsim_types.h"

/* matrix_create: crea una matrice quadrata dim x dim (azzerata). */
Matrix matrix_create(int dim);

/* matrix_free: dealloca i dati interni di una matrice. */
void matrix_free(Matrix *m);

/* --- Fase 1: Riduzione (prodotto tra matrici a coppie) ---
 * Moltiplica le matrici in list[] a coppie sfruttando la proprietà
 * associativa del prodotto. Ad ogni passo, le coppie (adjacent pairs)
 * vengono processate in parallelo. list[0] conterrà il risultato finale.
 *   list:    array di puntatori a Matrix
 *   count:   numero di matrici in list
 *   nthreads:thread da usare per il parallelismo
 *   ritorno: puntatore alla matrice risultato (list[0]) */
Matrix *mult_and_reduce_matrices(Matrix **list, size_t count, int nthreads);

/* final_vector_multiply: calcola matrice * vettore di stato.
 *   m:   matrice ridotta del circuito
 *   v:   vettore di stato iniziale
 *   ritorno: nuovo vettore risultato (da freeare dal chiamante) */
double complex *final_vector_multiply(const Matrix *m, const double complex *v);

/* --- Fase 3: Misurazione (campionamento) ---
 * Campiona dalla distribuzione di probabilità indotta dallo stato finale.
 * Usa rand_r per la generazione dei numeri casuali (thread-safe).
 *   state: vettore di stato finale
 *   dim:   dimensione dello spazio (2^nqubits)
 *   shots: numero di campioni da generare
 *   ritorno: array di conteggi (dim int) da freeare dal chiamante */
int *measure(const double complex *state, int dim, int shots);

#endif