/* curves.h — Section 1 and Sections 14–17 where they can be computed over Q.
 *
 * Data types
 *   zpoly     a polynomial in one variable with bignum integer coefficients; read from
 *             text such as "(t^3+3t)^2" (Mason–Stothers, binary forms F(X,Y) = Y^r f(X/Y))
 *   bform     a binary form of degree r over Z, made primitive, with h(F)
 *   perm      a permutation of {1..n} (Belyi maps by their monodromy)
 *
 * Processes
 *   mason_report       Mason–Stothers for f + g = h: degrees, distinct roots of fgh, the
 *                      Wronskian f'g - fg' and the divisibility gcd(fgh, (fgh)') | W behind the proof
 *   form_eval          Theorem B over Q at one point: h(P), the truncated count N^(1)_Q(F, P)
 *                      (primes p with p | F(x, y) after making F primitive), the defect
 *                      (r - 2 - eta) h(P) - N^(1)
 *   form_search        the largest defect over a box of points: a lower bound for the constant
 *                      C_{1,r,eta} (1 + h(F)) of Theorem B for this F (it is not effective in the paper)
 *   frey_report        the Frey–Hellegouarch curve y^2 = x(x - a)(x + b): Delta = 16 (abc)^2,
 *                      c4, v2(c4) = 4, multiplicative reduction at odd p | abc checked by
 *                      counting points (a_p = +-1), Szpiro ratio bounds
 *   family_report      1 + (3^m - 1) = 3^m, m = 2^j: v2 = j + 2 and c / rad(abc) >= 2^(j+1)/3
 *   belyi_report       Riemann–Hurwitz for a degree-n cover of P^1 branched over 0, 1, oo given
 *                      by permutations s0 s1 soo = 1: genus, n - (2g - 2) points over the three
 *                      values, the Elkies margin (1 + eps)(n - 2g + 2) < n
 *   rh17_report        the identity (17.1) for a linear projection of a curve of degree N */
#ifndef ABCP_CURVES_H
#define ABCP_CURVES_H
#include "bn.h"
#include "triple.h"
#include <stdio.h>

typedef struct { int deg; bn *c; } zpoly;     /* c[0..deg]; deg = -1 for 0 */
void zpoly_init(zpoly *f);
void zpoly_clear(zpoly *f);
void zpoly_set(zpoly *r, const zpoly *a);
void zpoly_add(zpoly *r, const zpoly *a, const zpoly *b);
void zpoly_sub(zpoly *r, const zpoly *a, const zpoly *b);
void zpoly_mul(zpoly *r, const zpoly *a, const zpoly *b);
void zpoly_deriv(zpoly *r, const zpoly *a);
void zpoly_gcd(zpoly *r, const zpoly *a, const zpoly *b);   /* primitive, positive leading coefficient */
int  zpoly_divides(const zpoly *b, const zpoly *a);         /* b | a in Q[t] */
int  zpoly_rad_deg(const zpoly *a);                         /* number of distinct complex roots */
int  zpoly_parse(zpoly *f, const char *s, char *err, int errlen);
void zpoly_sprint(char *buf, int len, const zpoly *f);

int  mason_report(FILE *o, const char *f, const char *g, const char *h);

typedef struct { int r; zpoly f; bn content; double hF; int squarefree; char text[256]; } bform;
int  bform_parse(bform *F, const char *s, int r, char *err, int errlen);   /* "abc" = XY(X+Y) */
void bform_clear(bform *F);
typedef struct { long x, y; double hP, N, defect; int exact; uint64_t primes[32]; int np; } formpt;
int  form_eval(const bform *F, long x, long y, double eta, formpt *out);
int  form_report(FILE *o, const char *form, int r, long x, long y, double eta, long box);

int  frey_report(FILE *o, const triple *t, int verbose);
void family_report(FILE *o, int jmax);
int  belyi_report(FILE *o, const char *s0, const char *s1, int n);
void rh17_report(FILE *o, int N, int g, int nD, int r);
#endif
