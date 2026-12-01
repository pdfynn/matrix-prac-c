#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "matrix.h"

// Search TODO to find the locations where code needs to be completed

#define     NUM_THREADS     2

typedef struct {
    unsigned int id;
    TMatrix *m, *n, *t;
} thread_arg_t;

static void * thread_main(void * p_arg)
{
    thread_arg_t *arg = p_arg;
    TMatrix *m = arg->m, *n = arg->n, *t = arg->t;

    // each thread computes rows id, id + NUM_THREADS, id + 2*NUM_THREADS, ...
    for (unsigned int i = arg->id; i < m->nrows; i += NUM_THREADS) {
        for (unsigned int j = 0; j < n->ncols; j++) {
            TElement sum = (TElement)0;
            for (unsigned int k = 0; k < m->ncols; k++)
                sum += m->data[i][k] * n->data[k][j];
            t->data[i][j] = sum;
        }
    }
    return NULL;
}

/* Return the sum of two matrices.
 *
 * If any pthread function fails, report error and exit. 
 * Return NULL if anything else is wrong.
 *
 * Similar to mulMatrix, but with multi-threading.
 */
TMatrix * mulMatrix_thread(TMatrix *m, TMatrix *n)
{
    if (    m == NULL || n == NULL
         || m->ncols != n->nrows )
        return NULL;

    TMatrix * t = newMatrix(m->nrows, n->ncols);
    if (t == NULL)
        return t;

    pthread_t       threads[NUM_THREADS];
    thread_arg_t    args[NUM_THREADS];
    int             rv;

    for (unsigned int i = 0; i < NUM_THREADS; i++) {
        args[i].id = i;
        args[i].m = m;
        args[i].n = n;
        args[i].t = t;
        rv = pthread_create(&threads[i], NULL, thread_main, &args[i]);
        if (rv) {
            fprintf(stderr, "pthread_create() failed: %d\n", rv);
            exit(EXIT_FAILURE);
        }
    }

    for (unsigned int i = 0; i < NUM_THREADS; i++) {
        rv = pthread_join(threads[i], NULL);
        if (rv) {
            fprintf(stderr, "pthread_join() failed: %d\n", rv);
            exit(EXIT_FAILURE);
        }
    }
    return t;
}
