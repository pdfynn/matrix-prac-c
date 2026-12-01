# Pthreads Practice: Parallel Matrix Multiplication & Printer Job Queue

> 📚 **This is a personal practice / learning project.**
> I'm working through systems programming exercises in C (originally from a CSE 3100-style homework set) to get comfortable with **POSIX threads**, **mutexes**, and **manual memory management**. It's not a production library, and the code favors clarity over performance. Feedback is welcome!

---

## Table of Contents

- [What I'm Practicing](#what-im-practicing)
- [Project Structure](#project-structure)
- [Part 1: Matrix Library + Multithreaded Multiplication](#part-1-matrix-library--multithreaded-multiplication)
- [Part 2: Printer Job Queue (Mutex Synchronization)](#part-2-printer-job-queue-mutex-synchronization)
- [Building](#building)
- [Running](#running)
- [Sample Output](#sample-output)
- [What I Learned](#what-i-learned)
- [Known Limitations / Things I'd Improve](#known-limitations--things-id-improve)
- [Acknowledgements](#acknowledgements)

---

## What I'm Practicing

| Topic | Where |
|---|---|
| Dynamic 2-D array allocation in C (single contiguous block + row pointers) | `matrix.c` → `newMatrix()` / `freeMatrix()` |
| Basic linear algebra ops (add, multiply, transpose, compare) | `matrix.c` |
| Splitting work across threads with `pthread_create` / `pthread_join` | `mmul.c` |
| Passing per-thread arguments safely via structs | `mmul.c`, `printing.c` |
| Protecting shared state with `pthread_mutex_t` | `printing.c` |
| Keeping critical sections small so threads actually run in parallel | `printing.c` → `printer_main()` |
| Error handling for pthread return codes | `printing.c` → `check_pthread_return()` |
| Measuring speedup of serial vs. parallel code | `test-mmul.c` |

---

## Project Structure

```
.
├── Makefile            # Builds both programs (gcc, -pthread, -std=c99)
├── matrix.h            # TMatrix type + function prototypes
├── matrix.c            # Matrix allocation, fill, transpose, print, compare, add, multiply
├── mmul.c              # Multithreaded matrix multiplication (mulMatrix_thread)
├── test-mmul.c         # Test driver: compares serial vs. threaded results + timing
├── printing.c          # Printer simulation: N printer threads share one job queue
└── check-printing.py   # Validates printing output (order, totals, load balance)
```

---

## Part 1: Matrix Library + Multithreaded Multiplication

### The matrix type

```c
typedef struct Matrix {
    unsigned int nrows;
    unsigned int ncols;
    TElement **data;     // TElement is #defined as double
} TMatrix;
```

### Memory layout

Instead of calling `malloc` once per row, `newMatrix()` makes **three** allocations:

1. The `TMatrix` struct itself
2. An array of `nrows` row pointers
3. **One contiguous block** of `nrows * ncols` elements

Each row pointer is then pointed into the big block:

```c
for (size_t i = 0; i < nrows; i++)
    data[i] = storage + i * ncols;
```

This keeps `m->data[i][j]` syntax while making the data cache-friendly and making `freeMatrix()` simple: free `data[0]` (the storage), then `data`, then the struct. If any allocation fails, everything allocated so far is freed and `NULL` is returned.

### Functions implemented

| Function | Description |
|---|---|
| `newMatrix(r, c)` | Allocate an `r × c` matrix (returns `NULL` on failure or zero size) |
| `freeMatrix(m)` | Release all memory owned by `m` (safe on `NULL`) |
| `fillMatrix(m)` | Fill with pseudo-random values (fixed seed for reproducibility) |
| `transposeMatrix(m)` | Return a new transposed matrix in O(rows × cols) |
| `printMatrix(m)` | Print the matrix row by row |
| `compareMatrix(m, n)` | `0` if equal within `EPSILON`, `1` if different, `-1` on bad input |
| `addMatrix(m, n)` | Element-wise sum (new matrix) |
| `mulMatrix(m, n)` | Standard triple-loop multiplication (serial) |
| `mulMatrix_thread(m, n)` | Same result, computed with `NUM_THREADS` pthreads |

### How the threaded version splits work

Each thread gets a small argument struct with its `id` and pointers to the input/output matrices. Rows are distributed **round-robin (interleaved)**:

```
thread 0 → rows 0, 2, 4, 6, ...
thread 1 → rows 1, 3, 5, 7, ...
```

```c
for (unsigned int i = arg->id; i < m->nrows; i += NUM_THREADS) { ... }
```

Because every thread writes to **different rows** of the output matrix and only *reads* the inputs, there's no shared mutable state, so **no lock is needed**. The main thread just creates the workers and joins them all before returning.

---

## Part 2: Printer Job Queue (Mutex Synchronization)

`printing.c` simulates several printers (threads) pulling jobs from one shared queue. Each job has a random "length", and printing is simulated with `usleep`.

### The race condition

"Check if jobs remain" and "fetch the next job" are two separate steps. Without synchronization, two printers could both see one job left and both try to fetch it, or fetch the same job index twice.

### The fix

Both steps happen **inside one critical section**, and the slow "printing" happens **outside** it:

```c
pthread_mutex_lock(&jq->mutex);
if (q_num_jobs(jq) <= 0) {
    pthread_mutex_unlock(&jq->mutex);
    break;
}
job = q_fetch_job(jq, pprinter->id);
pthread_mutex_unlock(&jq->mutex);

print_job(job);   // runs in parallel with other printers
```

If `print_job()` were inside the lock, only one printer could work at a time and the threads would be pointless.

The mutex is initialized before the threads are created and destroyed after they're all joined. Every pthread call's return value is checked through `check_pthread_return()`.

### Validation script

`check-printing.py` reads the program's output and checks that:

- jobs were fetched **in order** with no duplicates or skips,
- each printer's reported total matches the jobs it actually fetched,
- the grand total equals the number of jobs, and
- the work is **reasonably balanced** (every printer is within ±30% of the average).

---

## Building

Requirements: `gcc` (or `clang`), `make`, POSIX threads, and Python 3 for the checker script.

```bash
make          # builds ./test-mmul and ./printing
make clean    # removes object files and binaries
```

Compiler flags: `-Wall -pthread -g -std=c99`

---

## Running

### Matrix multiplication

```bash
./test-mmul [nrows [ncols [ncols2]]] [-tN]
```

| Argument | Meaning | Default |
|---|---|---|
| `nrows` | rows of the first matrix | 6 |
| `ncols` | cols of the first matrix (= rows of the second) | 6 |
| `ncols2` | cols of the second matrix | 6 |
| `-tN` | run each version `N` times and print the timing / speedup | off |

```bash
./test-mmul                      # quick correctness check
./test-mmul 500 500 500 -t3      # bigger matrices, 3 runs, show timing
```

### Printer simulation

```bash
./printing [-p N] [-j N] [-d]
```

| Flag | Meaning | Default |
|---|---|---|
| `-p N` | number of printer threads | 2 |
| `-j N` | total number of jobs | 20 |
| `-d` | demo mode: one printer, no threads | off |

```bash
./printing -p 3 -j 30
./printing -p 3 -j 30 | python3 check-printing.py && echo "PASS"
```

---

## Sample Output

Matrix multiplication (500×500 × 500×500, 2 threads, Apple Silicon):

```
$ ./test-mmul 500 500 500 -t3
Good work!
num_runs=3 time1=0.2173 time2=0.0997 speedup=2.1787
```

About a **2× speedup with 2 threads**, which is what you'd expect for an embarrassingly parallel workload.

Printer simulation (3 printers, 30 jobs), last few lines:

```
$ ./printing -p 3 -j 30
num_printers=3
num_jobs=30
Printer   0 fetched   job  0
Printer   1 fetched   job  1
...
Printer   2 fetched   job 29
Printer   0 completed 10 jobs.
Printer   1 completed 11 jobs.
Printer   2 completed 9 jobs.
Total completed is 30.
```

*(Exact distribution varies run to run because of thread scheduling.)*

---

## What I Learned

- **Contiguous allocation** for 2-D arrays is simpler to free and friendlier to the cache than one `malloc` per row.
- **Partitioning output** so each thread owns its own slice removes the need for locks entirely. That's the easiest kind of concurrency.
- **Check-then-act is a race.** Checking a condition and acting on it must happen atomically under the same lock.
- **Keep critical sections short.** Holding a lock during slow work serializes your threads.
- **Always check pthread return values.** They return error codes directly; they don't set `errno`.
- **Pass each thread its own argument struct.** Sharing one struct (or a loop variable's address) across threads is a classic bug.

---

## Known Limitations / Things I'd Improve

- `NUM_THREADS` is a compile-time constant (2). It could be a runtime argument or use the core count (`sysconf(_SC_NPROCESSORS_ONLN)`).
- `addMatrix_thread()` is declared in `matrix.h` but not implemented.
- `compareMatrix()` returns `-1` for mismatched dimensions, while its comment says `-2`.
- The serial multiply uses the naive i-j-k loop order. Transposing the second matrix first (or using i-k-j order) would improve cache behavior.
- `check-printing.py` uses non-raw regex strings, which cause `SyntaxWarning`s on newer Python versions (harmless, but should use `r'...'`).
- Timing uses `setitimer`/`ITIMER_REAL`; `clock_gettime(CLOCK_MONOTONIC)` would be more precise.

---

## Acknowledgements

The starter code, test driver (`test-mmul.c`), and checker script were provided as part of a university systems programming course (CSE 3100). My work was completing the `TODO` sections: matrix operations, the threaded multiply, and the thread/mutex logic in the printer simulation.

This repo is for **my own learning and portfolio purposes only**. If you're currently taking a similar course, please do your own work and follow your school's academic integrity policy. 🙂
