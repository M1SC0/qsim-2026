# QSim 2026

Simulatore C multi-thread di circuiti quantistici.

## Compilazione

```bash
make
```

Produce l'eseguibile `qsim`.

## Utilizzo

```bash
./qsim -a init.q -b circ.q -c N
```

- `-a` file con `#qubits N` e `#init [vettore]`
- `-b` file con `#define` (definizione porte) e `#circ` (circuito)
- `-c` numero di thread

Esempio:

```bash
./qsim -a util/H2-init.q -b util/H2-circ.q -c 4
```

## Output

- Se `#circ` **non** contiene `measure`: stampa lo stato finale come vettore.
- Se `#circ` contiene `measure <M>`: stampa la distribuzione stimata con M
  campioni (es. `00@0.25`).

## Le tre fasi

### 1. Riduzione (prodotto tra matrici a coppie)

Il circuito è un array di puntatori a Matrix, uno per ogni gate elencato
in #circ. Moltiplicarli tutti in sequenza è costoso, ma il prodotto
matriciale è associativo: (A·B)·C = A·(B·C). Possiamo quindi raggruppare le
moltiplicazioni a coppie e svolgerle in parallelo.

L'algoritmo è iterativo. Parte con step = 1. Ogni thread moltiplica la
matrice in posizione i per quella in posizione i+step, partendo da indici
diversi per non sovrapporsi. Il risultato sovrascrive la matrice di destra,
la matrice di sinistra viene liberata. Step raddoppia (2, 4, 8...) e si
ripete finché non resta una sola matrice in lista[0].

### 2. Evoluzione (prodotto matrice-vettore)

La matrice ridotta (unica) viene moltiplicata per il vettore di stato
iniziale. Per ogni riga i della matrice, si calcola il prodotto scalare
tra la riga e il vettore, e si scrive il risultato in out[i]. Il vettore
out è allocato con malloc e restituito al chiamante.

Non c'è parallelismo in questa fase perché è una singola moltiplicazione
matrice-vettore, non un insieme di operazioni indipendenti.

### 3. Misurazione (campionamento)

Dallo stato finale (vettore di complessi) si costruisce un array di
probabilità reali.

Per campionare, ogni thread usa rand_r con un seed derivato da
pthread_self(). rand_r è un generatore thread-safe
perché ogni thread modifica il proprio seed senza condividerlo.

Il campionamento funziona così: si genera un numero r in [0,1),
poi si scorrono le probabilità accumulandole in una somma cumulativa.
Quando r <= somma_cumulativa, l'indice corrente è il campione.

I campioni vengono divisi tra i thread ed ogni thread ha un array
counts locale allocato con calloc. Alla fine i conteggi vengono sommati
in un array totale, le probabilità vengono liberate, e l'array totale viene restituito.

## Formato file input

### init.q

```
#qubits 2
#init [ 1.0+i0.0,  0.0+i0.0,  0.0+i0.0,  0.0+i0.0 ]
```

### circ.q

```
#define X [(0, 1) (1, 0)]
#define H [(0.707, 0.707) (0.707, -0.707)]

#circ X H measure 100
```

- #define <nome> [ (re, im) (re, im) ... ] — definisce una porta.
- #circ <gate1> <gate2> ... [measure N] — sequenza del circuito.
  Se measure N è presente, esegue N campionamenti invece di stampare lo
  stato finale.