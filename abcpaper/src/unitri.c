/* unitri.c — see unitri.h */
#include "unitri.h"
#include "witt.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

void ut_identity(utmat *g, uint64_t p, int s) { memset(g, 0, sizeof *g); g->n = s + 1; g->p = p; g->s = s; g->mod = ipow64(p, s); for (int i = 0; i < g->n; i++) g->a[i][i] = 1 % g->mod; }
void ut_mul(utmat *r, const utmat *x, const utmat *y)
{
    utmat t; ut_identity(&t, x->p, x->s);
    for (int i = 0; i < x->n; i++) for (int j = i; j < x->n; j++) {
        uint64_t s = 0;
        for (int k = i; k <= j; k++) s = (s + mulmod(x->a[i][k], y->a[k][j], x->mod)) % x->mod;
        t.a[i][j] = s;
    }
    *r = t;
}
void ut_inv(utmat *r, const utmat *x)
{
    /* x = 1 + N with N nilpotent: x^-1 = sum_k (-N)^k (finite geometric series) */
    utmat N = *x, acc, pw; ut_identity(&acc, x->p, x->s); ut_identity(&pw, x->p, x->s);
    for (int i = 0; i < x->n; i++) N.a[i][i] = 0;
    for (int i = 0; i < x->n; i++) for (int j = 0; j < x->n; j++) N.a[i][j] = (x->mod - N.a[i][j]) % x->mod;
    for (int k = 1; k < x->n; k++) {
        utmat t = pw; for (int i = 0; i < x->n; i++) for (int j = 0; j < x->n; j++) { uint64_t s = 0; for (int m = 0; m < x->n; m++) s = (s + mulmod(t.a[i][m], N.a[m][j], x->mod)) % x->mod; pw.a[i][j] = s; }
        for (int i = 0; i < x->n; i++) for (int j = 0; j < x->n; j++) acc.a[i][j] = (acc.a[i][j] + pw.a[i][j]) % x->mod;
    }
    *r = acc;
}
void ut_iota(utmat *g, uint64_t p, int s, uint64_t y) { ut_identity(g, p, s); g->a[0][s] = y % g->mod; }
void ut_elem(utmat *g, uint64_t p, int s, int i, int j, uint64_t x) { ut_identity(g, p, s); g->a[i][j] = x % g->mod; }
int ut_equal(const utmat *x, const utmat *y) { for (int i = 0; i < x->n; i++) for (int j = 0; j < x->n; j++) if (x->a[i][j] != y->a[i][j]) return 0; return 1; }

/* low part (slots < w) and high part (slots >= w) of an element of Z/p^s, read in Witt slots */
static void split_slots(uint64_t v, uint64_t p, int s, int w, uint64_t *lo, uint64_t *hi)
{
    uint64_t sl[W_MAXS], m = ipow64(p, s), L = 0;
    witt_int_to_slots(v, p, s, sl);
    for (int i = 0; i < s && i < w; i++) L = (L + mulmod(ipow64(p, i), witt_teich(sl[i], p, s), m)) % m;
    *lo = L; *hi = (v + m - L) % m;
}
int ut_in_L(const utmat *g)
{
    for (int i = 0; i < g->n; i++) for (int j = i + 1; j < g->n; j++) { uint64_t lo, hi; split_slots(g->a[i][j], g->p, g->s, j - i, &lo, &hi); if (hi) return 0; }
    return 1;
}
int ut_in_H(const utmat *g)
{
    for (int i = 0; i < g->n; i++) for (int j = i + 1; j < g->n; j++) { int w = j - i; if (w < g->s && g->a[i][j] % ipow64(g->p, w)) return 0; if (w >= g->s && g->a[i][j]) return 0; }
    return 1;
}
void ut_normal_form(const utmat *g, utmat *N, utmat *h)
{
    ut_identity(N, g->p, g->s); ut_identity(h, g->p, g->s);
    uint64_t m = g->mod;
    for (int w = 1; w < g->n; w++) for (int i = 0; i + w < g->n; i++) {
        int j = i + w;
        uint64_t rhs = g->a[i][j];
        for (int k = i + 1; k < j; k++) rhs = (rhs + m - mulmod(N->a[i][k], h->a[k][j], m)) % m;
        uint64_t lo, hi; split_slots(rhs, g->p, g->s, w, &lo, &hi);
        N->a[i][j] = lo; h->a[i][j] = hi;
    }
}
void ut_print(FILE *o, const utmat *g, const char *name, int slots)
{
    fprintf(o, "  %s =\n", name);
    for (int i = 0; i < g->n; i++) {
        fprintf(o, "    [");
        for (int j = 0; j < g->n; j++) {
            if (j < i) { fprintf(o, " %*s", slots ? 2 * g->s + 1 : 5, "."); continue; }
            if (!slots) { fprintf(o, " %5llu", (unsigned long long)g->a[i][j]); continue; }
            uint64_t sl[W_MAXS]; witt_int_to_slots(g->a[i][j], g->p, g->s, sl);
            fprintf(o, " (");
            for (int k = 0; k < g->s; k++) fprintf(o, "%s%llu", k ? "," : "", (unsigned long long)sl[k]);
            fprintf(o, ")");
        }
        fprintf(o, " ]\n");
    }
}
static void ut_random(utmat *g, uint64_t p, int s, uint64_t *seed) { ut_identity(g, p, s); for (int i = 0; i < g->n; i++) for (int j = i + 1; j < g->n; j++) g->a[i][j] = rng_below(seed, g->mod); }
static void ut_random_H(utmat *g, uint64_t p, int s, uint64_t *seed) { ut_identity(g, p, s); for (int i = 0; i < g->n; i++) for (int j = i + 1; j < g->n; j++) { int w = j - i; g->a[i][j] = w >= s ? 0 : rng_below(seed, ipow64(p, s - w)) * ipow64(p, w); } }

int ut_checks(FILE *o, uint64_t p, int s, int trials, int quiet)
{
    int fails = 0; uint64_t seed = 2024 + p * 31 + (uint64_t)s;
    int c_nf = 1, c_H = 1, c_inv = 1, c_right = 1, c_left = 1, c_iota = 1, c_move = 1;
    for (int t = 0; t < trials; t++) {
        utmat g, g2, N, h, prod, x, y, z, Nx, hx;
        ut_random(&g, p, s, &seed);
        ut_normal_form(&g, &N, &h);
        ut_mul(&prod, &N, &h);
        if (!ut_equal(&prod, &g) || !ut_in_L(&N) || !ut_in_H(&h)) c_nf = 0;
        /* H is a subgroup */
        ut_random_H(&x, p, s, &seed); ut_random_H(&y, p, s, &seed);
        ut_mul(&z, &x, &y); if (!ut_in_H(&z)) c_H = 0;
        ut_inv(&z, &x); if (!ut_in_H(&z)) c_H = 0;
        ut_mul(&z, &z, &x); { utmat I; ut_identity(&I, p, s); if (!ut_equal(&z, &I)) c_inv = 0; }
        /* N(gh) = N(g) for h in H */
        ut_mul(&z, &g, &x); ut_normal_form(&z, &Nx, &hx); if (!ut_equal(&Nx, &N)) c_right = 0;
        /* N(g N(g')) = N(g g') */
        ut_random(&g2, p, s, &seed);
        utmat N2, h2, a1, a2, Na, ha, Nb, hb;
        ut_normal_form(&g2, &N2, &h2);
        ut_mul(&a1, &g, &N2); ut_mul(&a2, &g, &g2);
        ut_normal_form(&a1, &Na, &ha); ut_normal_form(&a2, &Nb, &hb);
        if (!ut_equal(&Na, &Nb)) c_left = 0;
        /* iota(y) L is already in normal form, with y added to the central entry */
        uint64_t yy = rng_below(&seed, g.mod);
        utmat io; ut_iota(&io, p, s, yy); ut_mul(&a1, &io, &N); ut_normal_form(&a1, &Na, &ha);
        { utmat want = N; want.a[0][s] = (want.a[0][s] + yy) % g.mod; if (!ut_equal(&Na, &want) || !ut_equal(&a1, &want)) c_iota = 0; }
        /* an elementary move on the right depends only on the base of x */
        int i0 = (int)rng_below(&seed, (uint64_t)s);
        uint64_t x1 = rng_below(&seed, g.mod), x2 = (x1 + p * rng_below(&seed, g.mod / p)) % g.mod;
        utmat e1, e2; ut_elem(&e1, p, s, i0, i0 + 1, x1); ut_elem(&e2, p, s, i0, i0 + 1, x2);
        ut_mul(&a1, &g, &e1); ut_mul(&a2, &g, &e2); ut_normal_form(&a1, &Na, &ha); ut_normal_form(&a2, &Nb, &hb);
        if (!ut_equal(&Na, &Nb)) c_move = 0;
    }
    /* commutators: [1 + x E_ij, 1 + y E_jk] = 1 + xy E_ik */
    int c_comm = 1;
    for (int t = 0; t < trials; t++) for (int i = 0; i + 2 < s + 1; i++) for (int j = i + 1; j + 1 < s + 1; j++) for (int k = j + 1; k < s + 1; k++) {
        uint64_t m = ipow64(p, s), x = rng_below(&seed, m), y = rng_below(&seed, m);
        utmat A, B, Ai, Bi, r, want;
        ut_elem(&A, p, s, i, j, x); ut_elem(&B, p, s, j, k, y); ut_inv(&Ai, &A); ut_inv(&Bi, &B);
        ut_mul(&r, &A, &B); ut_mul(&r, &r, &Ai); ut_mul(&r, &r, &Bi);
        ut_elem(&want, p, s, i, k, mulmod(x, y, m));
        if (!ut_equal(&r, &want)) c_comm = 0;
    }
    /* the s = 2 example: h = 1 + (0,u) E12, e = 1 + [1] E23: N(h) = N(1), he = e iota((0,u)) h, N(he) = e iota((0,u)) */
    int c_ex = -1;
    if (s == 2) {
        c_ex = 1;
        for (uint64_t u = 0; u < p; u++) {
            uint64_t m = p * p, v0u = p * witt_teich(u, p, 2) % m;       /* the Witt vector (0, u) */
            utmat h, e, io, he, rhs, N, hh, I;
            ut_elem(&h, p, 2, 0, 1, v0u); ut_elem(&e, p, 2, 1, 2, witt_teich(1, p, 2)); ut_iota(&io, p, 2, v0u); ut_identity(&I, p, 2);
            ut_normal_form(&h, &N, &hh); if (!ut_equal(&N, &I)) c_ex = 0;
            ut_mul(&he, &h, &e); ut_mul(&rhs, &e, &io); ut_mul(&rhs, &rhs, &h); if (!ut_equal(&he, &rhs)) c_ex = 0;
            ut_normal_form(&he, &N, &hh); ut_mul(&rhs, &e, &io); if (!ut_equal(&N, &rhs)) c_ex = 0;
        }
    }
    int all = c_nf && c_H && c_inv && c_right && c_left && c_iota && c_move && c_comm && c_ex != 0;
    if (!all) fails++;
    if (!quiet || !all) {
        fprintf(o, "  G = UT_%d(W_%d(F_%llu)), %d random trials:\n", s + 1, s, (unsigned long long)p, trials);
        fprintf(o, "    g = N(g) h with N(g) in L, h in H (Lemma 6.1)                  %s\n", c_nf ? "ok" : "FAIL");
        fprintf(o, "    H is a subgroup (products and inverses by the geometric series) %s\n", c_H && c_inv ? "ok" : "FAIL");
        fprintf(o, "    N(gh) = N(g) for h in H                                        %s\n", c_right ? "ok" : "FAIL");
        fprintf(o, "    N(g N(g')) = N(g g')  (left action on L)                         %s\n", c_left ? "ok" : "FAIL");
        fprintf(o, "    iota(y) L is in normal form with y added to the central entry   %s\n", c_iota ? "ok" : "FAIL");
        fprintf(o, "    N(g e(x)) depends only on the base of x                        %s\n", c_move ? "ok" : "FAIL");
        fprintf(o, "    [1 + x E_ij, 1 + y E_jk] = 1 + xy E_ik                         %s\n", c_comm ? "ok" : "FAIL");
        if (c_ex >= 0) fprintf(o, "    s = 2 example: N(h) = N(1), he = e iota((0,u)) h, N(he) = e iota((0,u)) for all u   %s\n", c_ex ? "ok" : "FAIL");
    }
    return fails;
}

/* number of monomials sum_k n_k c_k <= R (c_k > 0 integer weights), as a double */
static double count_monos(const long *c, int k, long R)
{
    double *dp = calloc((size_t)R + 1, sizeof(double));
    dp[0] = 1;
    for (int i = 0; i < k; i++) for (long r = c[i]; r <= R; r++) dp[r] += dp[r - c[i]];
    double s = 0; for (long r = 0; r <= R; r++) s += dp[r];
    free(dp);
    return s;
}
int packet_counts(packet_res *r, uint64_t p, int s, int q, double a, double t, char *err, int errlen)
{
    memset(r, 0, sizeof *r);
    if (s < 2 || s > 4 || !is_prime(p) || q < 2 || !(a > 0 && a < 0.5) || t < 0 || t > 0.25) { snprintf(err, errlen, "need 2 <= s <= 4, p prime, q >= 2, 0 < a < 1/2, 0 <= t <= 1/4"); return 0; }
    long P = (long)ipow64(p, s - 1), L0 = 4L * s * s;
    long Rc = L0 * q * P;
    if (Rc > 3000000) { snprintf(err, errlen, "L0 q P = %ld is too large to count exactly; lower p or q", Rc); return 0; }
    long cw[64], sw[64]; int k = 0;
    for (int w = 1; w <= s; w++) for (int e = 0; e < s + 1 - w; e++) for (int h = 0; h < w; h++) { sw[k] = (long)ipow64(p, h); cw[k] = w * sw[k]; k++; }
    r->s = s; r->p = p; r->q = q; r->a = a; r->t = t; r->W0 = k; r->L0 = (int)L0;
    r->b = count_monos(sw, k, (long)floor(a * q * P));
    r->b_at = count_monos(sw, k, (long)floor((a + t) * q * P));
    r->dimV = count_monos(cw, k, Rc);
    r->ratio = r->dimV / r->b;
    r->Cdim = pow(2.0 * L0 / a, k);
    r->growth = r->b_at / r->b;
    r->growth_bound = pow(1 + (t + (double)k / q) / a, k);
    return 1;
}
void packet_print(FILE *o, const packet_res *r)
{
    fprintf(o, "== Lemma 6.2  packet coordinates (counts) ==\n");
    fprintf(o, "  s = %d, p = %llu, q = %d, aperture a = %g, L0 = 4 s^2 = %d;  L has W0 = C(s+2,3) = %d slot coordinates\n", r->s, (unsigned long long)r->p, r->q, r->a, r->L0, r->W0);
    fprintf(o, "  slot h of a step-w entry has Carnot degree w p^h and small weight p^h\n");
    fprintf(o, "  packet dimension b = b(a) = #normal-form monomials of small weight <= a q P  = %.6g\n", r->b);
    fprintf(o, "  dim V = #monomials of Carnot degree <= L0 q P                               = %.6g\n", r->dimV);
    fprintf(o, "  (6.1): dim V / b = %.6g  <=  C_dim = (2 L0 / a)^W0 = %.6g : %s\n", r->ratio, r->Cdim, r->ratio <= r->Cdim ? "yes" : "NO");
    fprintf(o, "  (6.1): b(a+t)/b = %.6g  <=  (1 + (t + W0/q)/a)^W0 = %.6g  (t = %g): %s\n", r->growth, r->growth_bound, r->t, r->growth <= r->growth_bound ? "yes" : "NO (q not yet large enough)");
}
