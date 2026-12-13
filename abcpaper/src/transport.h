/* transport.h — Section 7: rational transport of packets.
 *
 * Data types
 *   hermite   the sampling map Phi (Taylor coefficients of orders < nu at the m nodes
 *             0..m-1 of polynomials of degree < m nu), the translation tau_t, and the
 *             transport R_t = Phi tau_t Phi^-1 as an exact rational matrix (Section 7.3)
 *   mword     a word in first-superdiagonal moves e_i(t) = 1 + t E_{i,i+1} (Section 7.4)
 * Processes
 *   hermite_build     exact R_t; checks R_t R_-t = I, the shift of nodes, the common
 *                     denominator (m!)^(2 nu), invertibility mod p > m, and the height
 *                     h_row(R_t) against 10 m nu log(2 + m + |t|)  (Lemma 7.3)
 *   box_size          log #X_L of the box of masks (7.3)
 *   word_for          write u in UT_{s+1}(Z) with |u_ij| <= M^(j-i) as a product of moves,
 *                     by decreasing rows, base-M digits and iterated commutators;
 *                     word length against U_s = 3 s^3 2^s */
#ifndef ABCP_TRANSPORT_H
#define ABCP_TRANSPORT_H
#include "bn.h"
#include <stdio.h>

typedef struct { int m, nu, N; long t; rat *R; int ok_inv, ok_shift, ok_den, ok_modp; double hrow, hbound, loginf, logfin; char den[160]; } hermite;
int  hermite_build(hermite *H, int m, int nu, long t, char *err, int errlen);
void hermite_clear(hermite *H);
void hermite_print(FILE *o, const hermite *H, int show);

double box_log_size(int s, double L);

typedef struct { int n, cap; int *row; long *t; } mword;
int  word_for(mword *w, const long *u, int s, long M, long *check_ok);   /* u is (s+1)x(s+1) row-major */
void mword_clear(mword *w);
int  transport_report(FILE *o, int m, int nu, long t, int s, long M, double L, int verbose);
#endif
