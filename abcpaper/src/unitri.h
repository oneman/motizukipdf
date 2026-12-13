/* unitri.h — Section 6: the upper unitriangular group over Witt vectors and packets.
 *
 * Data types
 *   utmat   an element of G(W_s(F_p)) = UT_{s+1}(W_s(F_p)) = UT_{s+1}(Z/p^s): entries are
 *           integers mod p^s, read in Witt slots through the integer map
 * Processes
 *   ut_mul, ut_inv, ut_iota (central translation iota(y) = 1 + y E_{1,s+1}),
 *   ut_elem (elementary move e(x) = 1 + x E_{i,i+1})
 *   ut_normal_form    Lemma 6.1: g = N(g) h with N(g) in L (each step-w entry uses only
 *                     slots 0..w-1) and h in H (each step-w entry in I_w), solved in
 *                     increasing step order by splitting slots at the step
 *   ut_checks         subgroup, uniqueness, N(gh) = N(g), N(g N(g')) = N(g g'),
 *                     iota(y) L in normal form, moves depend on the base only,
 *                     the paper's s = 2 example, the commutator identities
 *   packet_counts     Lemma 6.2 / (6.1): W0 = C(s+2,3) slot coordinates in L, the packet
 *                     dimension b(alpha) (normal-form monomials of small weight <= alpha q P)
 *                     and dim V (Carnot degree <= L0 q P), against C_dim = (2 L0/a)^W0 */
#ifndef ABCP_UNITRI_H
#define ABCP_UNITRI_H
#include <stdint.h>
#include <stdio.h>

#define UT_MAX 7
typedef struct { int n; uint64_t p, mod; int s; uint64_t a[UT_MAX][UT_MAX]; } utmat;   /* n = s + 1 */

void ut_identity(utmat *g, uint64_t p, int s);
void ut_mul(utmat *r, const utmat *x, const utmat *y);
void ut_inv(utmat *r, const utmat *x);
void ut_iota(utmat *g, uint64_t p, int s, uint64_t y);
void ut_elem(utmat *g, uint64_t p, int s, int i, int j, uint64_t x);   /* 1 + x E_ij, 0-based */
int  ut_equal(const utmat *x, const utmat *y);
int  ut_in_L(const utmat *g);
int  ut_in_H(const utmat *g);
void ut_normal_form(const utmat *g, utmat *N, utmat *h);
void ut_print(FILE *o, const utmat *g, const char *name, int slots);
int  ut_checks(FILE *o, uint64_t p, int s, int trials, int quiet);   /* returns failures */

typedef struct { int s; uint64_t p; int q; double a; int W0, L0; double b, b_at, dimV, ratio, Cdim, growth, growth_bound, t; } packet_res;
int  packet_counts(packet_res *r, uint64_t p, int s, int q, double a, double t, char *err, int errlen);
void packet_print(FILE *o, const packet_res *r);
#endif
