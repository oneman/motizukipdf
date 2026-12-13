/* linalg.h — rank over a prime field, used for the ranks in Sections 4, 5, 10 and 12. */
#ifndef ABCP_LINALG_H
#define ABCP_LINALG_H
#include <stdint.h>
/* incremental row echelon basis over F_p (p < 2^31) for vectors of length n */
typedef struct { int n; uint32_t p; int rank, cap; uint32_t **rows; int *piv; } echelon;
void echelon_init(echelon *e, int n, uint32_t p);
void echelon_clear(echelon *e);
int  echelon_add(echelon *e, const uint32_t *v);   /* 1 if v was independent (v is not modified) */
/* rank of a dense rows x cols matrix (row-major, entries reduced mod p) */
int  rank_modp(const uint32_t *A, int rows, int cols, uint32_t p);
#endif
