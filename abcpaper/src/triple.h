/* triple.h — primitive triples a + b = c (Section 1, Section 4.1–4.3, Section 13).
 *
 * Data types
 *   fint       an integer with its prime factorisation (primes < 2^63)
 *   triple     a + b = c, coprime, 1 <= a <= b, with H = log c, R = log rad(abc)
 *   probe_run  the construction of Section 4 for one triple: the E-grouping
 *              x = prod_e G_{x,e}^e (4.3), the digit tuple z in Z^f in base
 *              b = ceil(c^(1/k)) (Section 4.2), the digit polynomials g_{le},
 *              a_l = prod g_{le}^e (4.4), the exponents b_e, b'_e and the
 *              divisors h_l (4.5), the probe shapes S_{i,l} of (4.6) and the
 *              balance of their local norms, the "local saving" of (2.1).
 *
 * Processes
 *   triple_parse / triple_set_u64     build and check a triple
 *   probe_build                       run Section 4.2–4.3 on a triple
 *   probe_materialize                 for tiny parameters, write the probe
 *                                     matrices out entry by entry and check
 *                                     ranks, row blocks and Lemma 4.2's pairing
 *   abc_search / least_multiplier     enumerate triples (Theorem D census,
 *                                     the finite search of Section 13.2) */
#ifndef ABCP_TRIPLE_H
#define ABCP_TRIPLE_H
#include "bn.h"
#include "nt.h"
#include <stdio.h>

typedef struct { bn v; factors f; double logv; int hasv; } fint;   /* hasv = 0: too large to hold, only logv */
#define FINT_MAXLOG 2.0e6   /* larger factored inputs are kept as exponents and logarithms only */

typedef struct {
    fint x[3];          /* A1 = a <= A2 = b, A3 = c */
    bn rad;
    double H, R, loga, q;
    int jI;             /* c lies in I_j = [2^(2^j), 2^(2^(j+1))) */
    int nonsum;         /* set before parsing to accept a + b != c (hypothetical sizes for Section 4.3) */
} triple;

void   fint_init(fint *x);
void   fint_clear(fint *x);
int    fint_parse(fint *x, const char *s, char *err, int errlen); /* "123", "2^5*3*7^2", "2^5·3" */
void   fint_sprint(char *buf, int len, const fint *x);

void   triple_init(triple *t);
void   triple_clear(triple *t);
int    triple_parse(triple *t, const char *a, const char *b, const char *c, char *err, int errlen);
int    triple_set_u64(triple *t, uint64_t a, uint64_t b, char *err, int errlen);
int    triple_exceptional(const triple *t, double eta);  /* R <= (1 - eta) H */
void   triple_print(FILE *o, const triple *t);

/* ---- Section 4 ---- */
typedef struct {
    /* parameters */
    double eta, eps, rho, zeta;
    int E, T, J0, paper; long k;
    /* Section 4.2 */
    bn  *G[3];           /* G[l][e], e = 1..E (only when bigmode == 0) */
    double *logG[3];     /* log G_{le} */
    int bigmode;         /* 1: sizes too large for bignums; exponents and logarithms only (needs J0 = 0) */
    double logb;
    int *nd[3];          /* digit counts n_{le} */
    int *var0[3];        /* index in z of digit 0 of G_{le} */
    bn   base;           /* b = ceil(c^(1/k)) */
    bn  *z; int f;       /* z[0] = b, then the digits */
    long kl[3], kstar, U0;
    double sumlogG, excess_bound;
    int ok_apoly[3];     /* a_l(z) = A_l checked */
    /* Section 4.3 */
    long *be, *bpe, *ve;
    double mu[3];
    long L[3], degh[3];
    double logh[3];      /* log h_l(z) */
    double logd, logr, log_aspect;
    /* local norms, per unit T where noted */
    double inf_lo[3], inf_hi[3];          /* log ||S_l||_inf (not divided by T) */
    int    nprimes; uint64_t *pr; int *pl; double *pv;   /* valuations can exceed 2^63 at hypothetical sizes */  /* finite places p | abc: owner l, min valuation */
    double fin_saving;                    /* -sum_{v finite} min_l log||S_l||_v */
    double total_lo, total_hi, target;    /* sum_v min_l log||S_l||_v and -zeta T H */
    double paper_inf1, paper_fin, paper_total;  /* the paper's bounds (4.7) etc., times T */
    /* hypotheses of Section 4.1 */
    int hyp_k, hyp_rho, hyp_hmin1, hyp_hmin2;
    double need_k, need_H;
    char note[256];
} probe_run;

void probe_init(probe_run *p);
void probe_clear(probe_run *p);
/* eps <= 0: paper value eta/1000; E <= 0: paper value ceil(3/eps); rho <= 0: J0 given directly */
int  probe_build(probe_run *p, const triple *t, double eta, double eps, int E, long k, int T, int J0, char *err, int errlen);
void probe_print(FILE *o, const probe_run *p, const triple *t, int verbose);
/* entry-by-entry construction for tiny parameters; returns 0 if too large */
int  probe_materialize(FILE *o, const probe_run *p, const triple *t, long maxentries);

/* ---- enumeration ---- */
typedef struct { uint64_t a, b, c, rad; double q; } hit;
/* all primitive a + b = c, c <= N, with log c / log rad(abc) >= qmin; returns count, fills up to cap */
long abc_search(uint64_t N, double qmin, hit *out, long cap, long *nhits_q1);
/* Section 13.2: max of c^v / rad(abc)^(u+v) over c <= X; returns best triple */
int  least_multiplier(uint64_t X, long u, long v, hit *best, double *logK);

#endif
