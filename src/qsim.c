/* 
 * qsim.c — Nucleo della simulazione quantistica
 *
 * Implementa le tre fasi della simulazione:
 *   - Riduzione (moltiplicazione a coppie di matrici)
 *   - Evoluzione (prodotto matrice * vettore di stato)
 *   - Misurazione (campionamento)
*/

#include "qsim.h"
#include <stdlib.h>
#include <pthread.h>
#include <complex.h>

/* matrix_create: crea una matrice quadrata dim x dim di zeri.
 *   input: dim -> dimensione della matrice
 *   output: struct Matrix con data allocato (calloc) */
Matrix matrix_create(int dim) {
    Matrix m;
    m.dim = dim;
    m.data = calloc(dim * dim, sizeof(double complex));
    return m;
}

/* matrix_free: dealloca i dati interni di una matrice.
 *   input: m -> puntatore alla matrice da deallocare (data viene liberato e messo a NULL) */
void matrix_free(Matrix *m) {
    if (m->data) {
        free(m->data);
        m->data = NULL;
    }
}

// --- Riduzione ---

// Argomenti specifici per ogni thread (solo step e t_id cambiano)
typedef struct {
    size_t step;  // distanza tra le matrici da moltiplicare (raddoppia ad ogni iterazione)
    int t_id;     // ID del thread
} OpArgs;


// Variabili condivise da tutti i worker (impostate una volta da mult_and_reduce_matrices)
static Matrix **g_list = NULL;
static size_t g_count = 0;
static int g_nthreads = 0;

/* 
matrix_mult: calcola il prodotto di coppie di matrici distanti step.
                        Ogni thread parte da un indice diverso e, dopo aver moltiplicato le matrici distanti step
                        si sposta di g_nthreads * step * 2 per evitare sovrapposizioni con gli altri thread. 
                        In questo modo tutti i thread lavorano su coppie di matrici che non si sovrappongono.
   input:arg -> puntatore all'OpArgs del thread (contiene step e t_id)
   output: nessuno
*/
void *matrix_mult(void *arg) {
    OpArgs *op_args = (OpArgs *)arg;

    /* 
        Cicliamo fino a quando lo step è minore del numero di matrici. 
        Ad ogni ciclo, ogni thread deve spostarsi del doppio dello step 
        per evitare sovrapposizioni con gli altri thread
    */
    for (size_t i = op_args->t_id * (op_args->step * 2); 
        i + op_args->step < g_count; 
        i += g_nthreads * (op_args->step * 2)) 
        {        
            // Prendo le matrici da moltiplicare, distanziate di step
            Matrix *m_right = g_list[i];           
            Matrix *m_left  = g_list[i + op_args->step]; 
            int dim = m_right->dim;
           
            double complex *temp_data = calloc(dim * dim, sizeof(double complex));
            
            for (int r = 0; r < dim; r++) {
                for (int c = 0; c < dim; c++) {
                    double complex sum = 0;
                    for (int k = 0; k < dim; k++) {
                        sum += m_left->data[r * dim + k] * m_right->data[k * dim + c];
                    }
                    temp_data[r * dim + c] = sum;
                }
            }
            
            // Sostituisco la matrice destra col risultato e libero la sinistra
            matrix_free(m_right); 
            m_right->data = temp_data;
            
            matrix_free(m_left); 
            free(m_left);        
        }   
    
    return NULL;
}

/* mult_and_reduce_matrices: moltiplica a coppie le matrici in list usando
 * la proprieta' associativa del prodotto. Ogni passo viene raddoppiato lo step
 * una variabile che tiene conto di quanto distanziate sono le matrici da moltiplicare (inizia da 1, poi 2, 4, 8, ...)
 * input:
 *   list      -> array di puntatori a Matrix
 *   count:    -> numero di matrici
 *   nthreads: -> numero di thread
 * output:     -> puntatore alla matrice risultante (list[0]) */
Matrix *mult_and_reduce_matrices(Matrix **list, size_t count, int nthreads) {

    if (count == 0) return NULL;

    size_t step = 1;
    
    // Array di thread per avviare tutti i thread in parallelo
    pthread_t threads[nthreads];
    // Array di OpArgs, la struct che contiene gli argomenti per ogni thread
    OpArgs args[nthreads];

    // Imposta le variabili condivise una volta sola (nessuna copia per thread)
    g_list = list;
    g_count = count;
    g_nthreads = nthreads;

    // Eseguo il ciclo fino a quando lo step e' minore del numero di matrici, quindi fino a quando rimango con un unica matrice finale
    while (step < count) {
        for (int t = 0; t < nthreads; t++) {
            args[t].step = step;
            args[t].t_id = t;

            pthread_create(&threads[t], NULL, matrix_mult, &args[t]);
        }
        
        // Attendo che tutti i thread finiscano prima di procedere al prossimo step
        for (int t = 0; t < nthreads; t++) {
            pthread_join(threads[t], NULL);
        }
        // Raddoppio lo step per il prossimo ciclo, in modo da moltiplicare coppie di matrici sempre più distanti
        step *= 2; 
    }
    
    return list[0];
}

// --- Evoluzione ---

/* final_vector_multiply: calcola il prodotto matrice-vettore.
 *   input: m -> matrice (ridotta) del circuito
 *          v -> vettore di stato iniziale
 *   output: nuovo vettore risultato (da freeare dal chiamante) */
double complex *final_vector_multiply(const Matrix *m, const double complex *v) {
    double complex *out = malloc(m->dim * sizeof(double complex));

    for (int i = 0; i < m->dim; i++) {
        double complex sum = 0;
        for (int j = 0; j < m->dim; j++)
            sum += m->data[i * m->dim + j] * v[j];
        out[i] = sum;
    }
    return out;
}

// --- Misurazione ---

// Probabilità e dimensione condivise da tutti i worker (impostate una volta da measure)
static const double *g_probs = NULL;
static int g_dim = 0;

// Struttura per i worker di misurazione: ogni thread riceve il
// proprio array locale di conteggi e il numero di campioni da generare.
typedef struct {
    int *counts;
    int count;
} MeasureThreadArgs;

/*
 * measure_worker: genera count campioni dalla distribuzione g_probs[].
 *                 Ogni thread ha il proprio seed (rand_r, thread-safe).
 * input: arg -> punta a MeasureThreadArgs (counts locale, count)
 * output: nessuno
*/
void *measure_worker(void *arg) {
    MeasureThreadArgs *a = (MeasureThreadArgs *)arg;

    // Creo un seed usando l'id del thread
    unsigned int seed = (unsigned int)pthread_self();

    for (int s = 0; s < a->count; s++) {
        // Numero pseudo-casuale in [0, 1)
        double r = (double)rand_r(&seed) / (RAND_MAX + 1.0);
        // Cammino lineare sulle probabilità cumulative
        double cum = 0.0;
        for (int i = 0; i < g_dim; i++) {
            cum += g_probs[i];
            // Se il numero casuale è minore della somma cumulativa, incremento il conteggio per lo stato i e esco dal ciclo
            if (r <= cum) {
                a->counts[i] = a->counts[i] + 1;
                break;
            }
        }
    }

    return NULL;
}

/*
 * measure: campiona dalla distribuzione di probabilità dello stato finale.
 * input: state    -> vettore di stato finale (dimensioni dim)
 *        dim      -> numero di stati possibili (2^nqubits)
 *        shots    -> numero totale di campioni da generare
 * output: array di conteggi per ogni stato (da freeare dal chiamante)
*/
int *measure(const double complex *state, int dim, int shots) {
    // Calcolo delle probabilità con la regola di Born: P(i) = |alpha_i|^2
    double *probs = malloc(dim * sizeof(double));
    for (int i = 0; i < dim; i++) {
        double re = creal(state[i]);
        double im = cimag(state[i]);
        probs[i] = re * re + im * im;
    }

    // Imposto le variabili condivise (in lettura dai worker)
    g_probs = probs;
    g_dim = dim;

    if (g_nthreads < 1) return NULL;

    // Creazione dei thread per il campionamento parallelo
    pthread_t threads[g_nthreads];
    MeasureThreadArgs args[g_nthreads];

    // Calcolo del numero di campioni per ogni thread
    int base = shots / g_nthreads;
    int rem = shots % g_nthreads;

    // Avvio dei thread: a ciascuno il proprio array locale di conteggi e il numero di campioni da generare
    for (int i = 0; i < g_nthreads; i++) {
        args[i].counts = calloc(dim, sizeof(int));
        args[i].count = base;
        if (i < rem)
            args[i].count = args[i].count + 1;

        if (args[i].count > 0)
            pthread_create(&threads[i], NULL, measure_worker, &args[i]);
    }

    int *total_counts = calloc(dim, sizeof(int));
    for (int i = 0; i < g_nthreads; i++) {
        if (args[i].count > 0)
            pthread_join(threads[i], NULL);

        // Sommo i conteggi locali del thread i-esimo in total_counts
        for (int j = 0; j < dim; j++)
            total_counts[j] = total_counts[j] + args[i].counts[j];

        free(args[i].counts);
    }
    free(probs);
    return total_counts;
}