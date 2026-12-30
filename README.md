<div align="center">

# QSim 2026

A multi-threaded quantum circuit simulator written in **C** using `pthread`.

![C](https://img.shields.io/badge/C-00599C?style=flat-square&logo=c&logoColor=white)
![Make](https://img.shields.io/badge/Build-Make-427819?style=flat-square&logo=gnu&logoColor=white)

</div>

## Features
- Parallel matrix multiplication (reduction phase)
- Matrix-vector multiplication (evolution phase)
- Thread-safe sampling with `rand_r` (measurement phase)

## Build & Run

```bash
make
./qsim -a init.q -b circ.q -c N
```

- `-a`: file with `#qubits N` and `#init [vector]`
- `-b`: file with `#define` (gates) and `#circ` (circuit)
- `-c`: number of threads

Example:
```bash
./qsim -a H2-init.q -b H2-circ.q -c 4
```

## Output
- Without `measure`: prints the final state vector.
- With `measure <M>`: prints the estimated distribution over `M` samples (e.g. `00@0.25`).

## Input Format

`init.q`:
```text
#qubits 2
#init [ 1.0+i0.0, 0.0+i0.0, 0.0+i0.0, 0.0+i0.0 ]
```

`circ.q`:
```text
#define X [(0, 1) (1, 0)]
#define H [(0.707, 0.707) (0.707, -0.707)]
#circ X H measure 100
```
