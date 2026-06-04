#ifndef QSIM_TYPES_H
#define QSIM_TYPES_H

#include <complex.h>

// Struttura che rappresenta una matrice complessa
typedef struct {
    int dim;               // dimensione: dim = 2^n (n = numero di qubit)
    double complex *data;  // array linearizzato dim * dim di numeri complessi
} Matrix;

#endif
