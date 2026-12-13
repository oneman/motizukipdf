/* polar.h — Section 5: polarization of Witt polynomials.
 *
 * Data types
 *   signmat   the n x f sign matrix of Lemma 5.2, rows (u, w) in F_Q^2, entry
 *             (-1)^Tr(u x + w x^3) in the column of x in F_Q (binary BCH sample space)
 * Processes
 *   signmat_build      construct it for Q a power of two >= max(2, f), n a multiple of Q^2
 *   signmat_check      the moment conditions (5.1), exactly, by 2- and 4-wise column products
 *   sigma_check        the translation identity of the averaged products sigma_d (Section 5.1)
 *   koszul_freeness    Lemma 5.4: the largest degree through which
 *                      S = F_p[x_i]/(x_i^q) is free over F_p[t_1..t_f], t_j acting by
 *                      E_j = sum_i a_ij x_i, tested by the Hilbert series identity
 *                      (1 - z)^f H_S(z) = H_{S/(E)}(z) degree by degree */
#ifndef ABCP_POLAR_H
#define ABCP_POLAR_H
#include <stdint.h>
#include <stdio.h>

typedef struct { int n, f, Q, m; int8_t *a; } signmat;      /* a[i*f + j] = +-1 */
int  signmat_build(signmat *S, int f, int Q, int reps, char *err, int errlen);
void signmat_clear(signmat *S);
typedef struct { int ok2, ok4; long tuples; double maxdev2, maxratio4; int rank_after_delete, deleted; } signcheck;
void signmat_check(const signmat *S, signcheck *c, double cdel);
int  sigma_check(int n, uint64_t p, int trials);          /* returns failures */

typedef struct { int n, f, q, Dmax, free_through, paper_D; long dimS[64], dimQ[64], hilb[64]; int tested; } koszul_res;
int  koszul_freeness(const signmat *S, int q, uint32_t p, int Dmax, long maxdim, double c, koszul_res *r, char *err, int errlen);

void polar_report(FILE *o, int f, int Q, int reps, int q, int Dmax, double cdel);
#endif
