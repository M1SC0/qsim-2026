/* 
 * main.c — Punto d'ingresso del simulatore quantistico
 *
 * Gestisce la linea di comando, coordina le tre fasi della
 * simulazione (riduzione, evoluzione, misurazione) e produce
 * l'output formattato.
 *
*/

#include "parser.h"
#include "qsim.h"
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
print_complex: stampa un numero complesso in formato "a+ib" o "a-ib". Statica perché è una funzione di utilità locale a questo file.
input: z -> numero complesso da stampare
output: nessuno
*/
// Statica perché è una funzione di utilità locale a questo file.
static void print_complex(double complex z) {
    double re = creal(z);
    double im = cimag(z);
    if (im >= 0)
        printf("%.6f+i%.6f", re, im);
    else
        printf("%.6f-i%.6f", re, -im);
}

/*
print_vector: stampa un vettore di stato in formato leggibile. Statica perché è una funzione di utilità locale a questo file.
input: state -> vettore di stato da stampare
       dim   -> dimensione del vettore
output: nessuno
*/
static void print_vector(double complex *state, int dim) {
    printf("[\n");
    for (int i = 0; i < dim; i++) {
        printf("  ");
        print_complex(state[i]);
        if (i + 1 < dim) printf(",");
        printf("\n");
    }
    printf("]\n");
}

/* 
print_distribution: stampa la distribuzione di probabilità in formato leggibile. Statica perché è una funzione di utilità locale a questo file.
input: count   -> array di conteggi per ogni stato
        dim    -> dimensione dell'array (2^nqubits)
        shots  -> numero totale di campioni (il valore dopo measure)
        nqubit -> numero di qubit (per stampare gli stati in binario)
 output: nessuno
 */
static void print_distribution(const int *counts, int dim, int shots, int nqubits) {
    for (int i = 0; i < dim; i++) {
        for (int j = nqubits - 1; j >= 0; j--)
            printf("%d", (i >> j) & 1);
        printf("@%.6f\n", (double)counts[i] / shots);
    }
}

/*
main: punto d'ingresso del programma.
input: argc, argv -> argomenti della linea di comando
output: 0 = successo, 1 = errore
*/
int main(int argc, char *argv[]) {
    char *init_path = NULL;
    char *circ_path = NULL;
    int nthreads = 1;
    int opt;

    // Parsing della linea di comando con getopt
    while ((opt = getopt(argc, argv, "a:b:c:")) != -1) {
        switch (opt) {
            case 'a': init_path = optarg; break;
            case 'b': circ_path = optarg; break;
            case 'c':
                nthreads = atoi(optarg);
                if (nthreads <= 0) {
                    fprintf(stderr,
                        "Errore: il numero di thread deve essere almeno 1.\n");
                    return 1;
                }
                break;
            default:
                fprintf(stderr, "Uso: %s -a init.q -b circ.q -c nthreads\n",
                        argv[0]);
                return 1;
        }
    }

    // Verifica che i percorsi dei file siano validi
    if (!init_path || !circ_path) {
        fprintf(stderr, "Uso: %s -a init.q -b circ.q -c nthreads\n", argv[0]);
        return 1;
    }

    // Parsing del file init (#qubits e #init) e popolamento della struct InitArgs
    InitArgs init;
    if (parse_init_file(init_path, &init) != 0) {
        fprintf(stderr, "Errore: lettura file init '%s' fallita.\n", init_path);
        return 1;
    }

    // Parsing del file circuit (#define e #circ) e popolamento della struct CircArgs
    CircArgs circ;
    if (parse_circuit_file(circ_path, init.dim, &circ) != 0) {
        fprintf(stderr, "Errore: lettura file circuit '%s' fallita.\n", circ_path);
        free_init_args(&init);
        return 1;
    }

    /* Costruzione dell'array di matrici per i gate da applicare:
       - Creo un array di puntatori a Matrix
       - Per ogni indice creo l'aerea di memoria per la matrice, cerco il nome del gate tra quelli definiti
       - Creo la matrice
    */
    Matrix **gates = malloc(circ.gate_count * sizeof(Matrix *));
    for (size_t i = 0; i < circ.gate_count; i++) {
        gates[i] = malloc(sizeof(Matrix));
        // Cerco il nome del gate tra quelli definiti e copio la matrice corrispondente
        for (size_t j = 0; j < circ.def_count; j++) {
            if (strcmp(circ.gate_names[i], circ.defs[j].name) == 0) {
                *gates[i] = matrix_create(circ.defs[j].mat.dim);
                memcpy(gates[i]->data, circ.defs[j].mat.data,
                       gates[i]->dim * gates[i]->dim * sizeof(double complex));
                break;
            }
        }
    }

    // Moltiplicazione a coppie delle matrici (tramite l'utilizzo di threads) per ottenere la matrice finale del circuito
    Matrix *final_gate = mult_and_reduce_matrices(gates, circ.gate_count, nthreads);

    // Moltiplicazione matrice-vettore per ottenere lo stato finale
    double complex *final_state = final_vector_multiply(final_gate, init.state);

    // Misurazione (se è presente la parola chiave "measure" in #circ)
    if (circ.measure > 0) {
        // Campionamento dallo stato finale per ottenere la distribuzione di probabilità
        int *counts = measure(final_state, init.dim, circ.measure);
        print_distribution(counts, init.dim, circ.measure, init.nqubits);
        free(counts);
    } else {
        print_vector(final_state, init.dim);
    }

    // Deallocazione della memoria
    free(final_state);
    if (final_gate) {
        matrix_free(final_gate);
        free(final_gate);
    }

    free_init_args(&init);
    free_circ_args(&circ);

    return 0;
}
