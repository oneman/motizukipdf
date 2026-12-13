/* saving.h — the local saving (2.1) of Section 4.3 as a function of every parameter,
 * across many triples, and the crossover to the paper's regime.
 *
 * At J0 = 0 the probes (4.6) have a single column, their entries are h_l(z) z^I with
 * |I| <= L_l, and the local norms are exact:
 *
 *     log||S_l||_inf = log h_l(z) + L_l log b,     sum over finite v of min_l log||S_l||_v = -sum_l log h_l(z),
 *
 * so the sum that (2.1) bounds is  min_l (log h_l(z) + L_l log b) - sum_l log h_l(z).
 * J0 = 0 is the paper's own case at every T anyone can write down (J0 = floor(rho T) with
 * rho = eps/(400 s) and s = 2^ceil(10^6/eps)), and it is also the most favourable case:
 * J0 > 0 lowers every b'_e and raises every norm at infinity.  Likewise the limit
 * T -> infinity (T = 0 below) drops the rounding in floor(T x_e) and ceil(mu T), which
 * only ever costs.  So a failure found here is a failure for every T and every J0.
 *
 * Data types
 *   shape    the multiplicative shape of a triple: for each entry A_l, groups of primes
 *            (log p, exponent m, how many such primes).  A real triple has one prime per
 *            group and exact integer G_le, base and digits; a shape scaled by lambda
 *            multiplies every log p by lambda (sizes only, like `triple --hypothetical`)
 *   sv_par   eta, eps, E, and the base b: given by k (b = ceil(c^(1/k))), or directly
 *   sv_res   the norms per unit T, the sum, the two bounds of (2.1), and an exact
 *            decomposition of the sum into the paper's heuristic (R - log B)/2 plus overheads
 *   sv_cross the heights at which (2.1) starts to hold when a shape is scaled up
 *
 * Processes
 *   shape_from_triple, shape_scale
 *   sv_eval       one parameter set (agrees with probe_build at J0 = 0; `abcp selftest` checks)
 *   sv_best       the best free choice: every E in [2, Emax] and every base b
 *   sv_recipe     the paper's own choice: eps = eta/1000, E = ceil(3/eps), k = ceil((U0+2)/eps)
 *   sv_crossover  least scale lambda >= 1 at which the best choice / the recipe satisfy (2.1) */
#ifndef ABCP_SAVING_H
#define ABCP_SAVING_H
#include "nt.h"
#include "triple.h"
#include <stdio.h>

#define SV_MAXG NT_MAXF
typedef struct {
    int ng[3];
    double lp[3][SV_MAXG];      /* log p, times the scale */
    long m[3][SV_MAXG];         /* exponent of p in A_l */
    double cnt[3][SV_MAXG];     /* primes in the group (1 for a real triple) */
    uint64_t p[3][SV_MAXG];     /* the primes (exact mode) */
    int exact;                  /* a real triple with c < 2^126: G_le, b and digits are exact integers */
    u128 cval;
    double H, R, logA[3], lambda, q;
    char name[960];
} shape;

typedef struct {
    double eta, eps;
    int E;
    long k;                     /* > 0: b = ceil(c^(1/k)) (= ceil(e^(H/k)) for scaled shapes) */
    uint64_t b;                 /* > 0 and k == 0: this base directly */
    long T;                     /* 0: the limit T -> infinity */
} sv_par;

typedef struct {
    int E; long k; uint64_t b; double logb; long T; double eta, eps, zeta;
    double U0, kl[3], kstar, mu[3];
    int sidx;                   /* entry with the largest degree k* */
    int lstar;                  /* block that attains the minimum at infinity */
    double inf[3];              /* log||S_l||_inf / T */
    double fin;                 /* sum_l log h_l(z) / T: the saving at the finite places */
    double total;               /* sum over places of min_l log||S_l||_v, / T */
    double maxinf;              /* max_l log||S_l||_inf / T */
    double target;              /* -zeta H */
    double nu;                  /* total / H */
    int ok_sum, ok_max, holds;  /* total <= -zeta H;  maxinf <= 3 H;  both */
    /* total = heur + d_size + d_empty + d_partial + d_norm + d_rinf + d_group + d_efin + d_rfin (exact) */
    double heur;                /* (R - log B)/2: the paper's "net saving of about (H - R)/2" */
    double d_size;              /* alpha log A_s + (1 - alpha) log A_1 - (H + log A)/2: the eps share of mu_1 */
    double d_empty;             /* digit room of the factors G_le = 1, each a whole digit (n_le >= 1) */
    double d_partial;           /* digit room left in the top digit of the factors G_le > 1 */
    double d_norm;              /* log b: the T extra degrees allowed for the normalisation at the target */
    double d_rinf;              /* ceil(mu T)/T - mu, times log b */
    double d_group;             /* E-grouping loss at the finite places: sum_p (ceil(m_p/E) - 1) log p / 2 */
    double d_efin;              /* the 2 eps e in b_e */
    double d_rfin;              /* floor(T x_e)/T - x_e */
    int nempty;                 /* factors G_le = 1 */
    double ideal_fin;           /* sum_p (m_p - 1) log p / 2 */
} sv_res;

void shape_from_triple(const triple *t, shape *s);
void shape_scale(const shape *in, double lambda, shape *out);
double shape_eta_max(const shape *s);            /* 1 - R/H */
void shape_sprint(char *buf, int len, const shape *s);

int  sv_eval(const shape *s, const sv_par *P, sv_res *r);
/* best over E in [2, Emax] and the bases b_k = ceil(c^(1/k)), k = 1, 2, ... down to b = 2
 * (scaled shapes: a grid of bases from 2 up); among choices meeting the bound at infinity
 * it minimises the sum.  Returns the number of parameter sets tried. */
long sv_best(const shape *s, double eta, double eps, int Emax, long T, sv_res *best);
int  sv_recipe(const shape *s, double eta, long T, sv_res *r);
double sv_recipe_height(double eta, double *k_out);   /* the height (4.2) asks for: max(k log 2, (U0 log(k+1) + (k+U0+2) log 3 + 1)/eps) */

typedef struct {
    double H0, eta;
    double lam_free, H_free;     /* least scale with (2.1) for the best free choice (inf if > lam_max) */
    double lam_neg, H_neg;       /* least scale with a negative sum (some zeta > 0 works) */
    double lam_recipe, H_recipe; /* least scale with (2.1) for the paper's recipe */
    double H_42;                 /* the paper's sufficient height (4.2) */
    sv_res at_free, at_recipe;   /* the choices at those scales */
} sv_cross;
void sv_crossover(const shape *s, double eta, int Emax, double lam_max, sv_cross *x);

/* reports */
void sv_print_decomp(FILE *o, const sv_res *r, double H);
void sv_print_line(FILE *o, const sv_res *r, double H);

/* the record triples of quality above 1.5 (de Smit's list, via Wikipedia), factored */
extern const char *const sv_records[][3];
extern const int sv_nrecords;

#endif
