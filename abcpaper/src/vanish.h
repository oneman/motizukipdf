/* vanish.h — Section 3: simultaneous vanishing in Witt coordinates.
 *
 * Data type
 *   vanish_count  the exact counts behind Lemma 3.2 for chosen (eps, s, p, T0):
 *                 dim V (slot monomials in two Witt variables of degree <= D0 = T0 P
 *                 and energy <= L D0), the number of coefficient extractions that
 *                 conditions (a) and (b) need in one coordinate system, the
 *                 concentration statistics (3.1) of the positive-slot degrees, and
 *                 the density of positive parts on the (Z_X, Z_Y) grid.
 * Processes
 *   vanish_run          count everything for one parameter set
 *   zero_estimate       the recursion (3.3) of Lemma 3.4 and the bound Z_bad
 * The counts are the ones the proof of Lemma 3.2 makes; the lemma's conclusion
 * (fewer than dim V / 100 conditions per system) needs s >= 2^ceil(10^6/eps). */
#ifndef ABCP_VANISH_H
#define ABCP_VANISH_H
#include <stdint.h>
#include <stdio.h>

#define VGRID 48
typedef struct {
    double eps; int s; uint64_t p; long T0, D0, P;
    int m; double hm, nu, L, Delta_m;
    long Emax;                     /* energy bound floor(L D0) */
    double dimV, Mplus;            /* dim V, number of positive parts */
    double cond_a, cond_b;         /* extractions for (a), for (b) summed over e */
    int emax_b;                    /* largest e needing any (b) extraction */
    double frac_one, frac_three;   /* (a + b) / dim V for one and for three systems */
    double meanZX, m4;             /* E Z_X and ||Z_X - nu||_4 over the positive parts */
    double u, paper_frac;          /* u = Delta_m / eps and (u + 4u^2 + 2u^3)/0.003 */
    double grid[VGRID][VGRID];     /* density of positive parts on [0, L]^2 in (Z_X, Z_Y) */
} vanish_count;

int  vanish_run(vanish_count *v, double eps, int s, uint64_t p, long T0, char *err, int errlen);
void vanish_print(FILE *o, const vanish_count *v);

typedef struct { int s; double A[64], delta[64]; double log10_A1, log10_zbad_bound, log10_appendix; } zero_est;
void zero_estimate(zero_est *z, int s, double A, double delta, double T0);
void zero_print(FILE *o, const zero_est *z);

#endif
