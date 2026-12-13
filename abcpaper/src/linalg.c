/* linalg.c — see linalg.h */
#include "linalg.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>

void echelon_init(echelon *e, int n, uint32_t p) { memset(e, 0, sizeof *e); e->n = n; e->p = p; }
void echelon_clear(echelon *e) { for (int i = 0; i < e->rank; i++) free(e->rows[i]); free(e->rows); free(e->piv); memset(e, 0, sizeof *e); }
int echelon_add(echelon *e, const uint32_t *v)
{
    uint32_t p = e->p;
    uint32_t *w = malloc(sizeof(uint32_t) * (size_t)e->n);
    memcpy(w, v, sizeof(uint32_t) * (size_t)e->n);
    for (int r = 0; r < e->rank; r++) {
        int c = e->piv[r];
        if (!w[c]) continue;
        uint64_t f = w[c];                       /* rows are normalised: pivot entry 1 */
        const uint32_t *row = e->rows[r];
        for (int k = c; k < e->n; k++) if (row[k]) w[k] = (uint32_t)((w[k] + (uint64_t)(p - row[k]) * f) % p);
    }
    int c = 0; while (c < e->n && !w[c]) c++;
    if (c == e->n) { free(w); return 0; }
    uint64_t inv = invmod(w[c], p);
    for (int k = c; k < e->n; k++) w[k] = (uint32_t)(w[k] * inv % p);
    if (e->rank == e->cap) { e->cap = e->cap ? 2 * e->cap : 16; e->rows = realloc(e->rows, sizeof(uint32_t *) * (size_t)e->cap); e->piv = realloc(e->piv, sizeof(int) * (size_t)e->cap); }
    e->rows[e->rank] = w; e->piv[e->rank] = c; e->rank++;
    return 1;
}
int rank_modp(const uint32_t *A, int rows, int cols, uint32_t p)
{
    echelon e; echelon_init(&e, cols, p);
    for (int r = 0; r < rows && e.rank < cols; r++) echelon_add(&e, A + (size_t)r * (size_t)cols);
    int rk = e.rank; echelon_clear(&e); return rk;
}
