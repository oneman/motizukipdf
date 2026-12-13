/* polar.c — see polar.h */
#include "polar.h"
#include "linalg.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static const unsigned IRRED[] = { 0, 0x3, 0x7, 0xB, 0x13, 0x25, 0x43, 0x83, 0x11B, 0x211, 0x409, 0x805, 0x1053 };
static unsigned gf_mul(unsigned a, unsigned b, int m)
{
    unsigned r = 0, poly = IRRED[m];
    while (b) { if (b & 1) r ^= a; b >>= 1; a <<= 1; if (a >> m) a ^= poly; }
    return r;
}
static int gf_trace(unsigned x, int m) { unsigned t = 0, y = x; for (int i = 0; i < m; i++) { t ^= y; y = gf_mul(y, y, m); } return (int)(t & 1); }

int signmat_build(signmat *S, int f, int Q, int reps, char *err, int errlen)
{
    memset(S, 0, sizeof *S);
    int m = 0; while ((1 << m) < Q) m++;
    if ((1 << m) != Q || m < 1 || m > 12) { snprintf(err, errlen, "Q must be a power of two between 2 and 4096"); return 0; }
    if (f < 1 || f > Q) { snprintf(err, errlen, "need 1 <= f <= Q (Lemma 5.2 takes Q >= max(2, f))"); return 0; }
    if (reps < 1 || (long)reps * Q * Q > 4000000) { snprintf(err, errlen, "n = reps Q^2 too large"); return 0; }
    S->Q = Q; S->m = m; S->f = f; S->n = reps * Q * Q;
    S->a = malloc((size_t)S->n * (size_t)f);
    int row = 0;
    for (int r = 0; r < reps; r++)
        for (unsigned u = 0; u < (unsigned)Q; u++) for (unsigned w = 0; w < (unsigned)Q; w++, row++)
            for (int j = 0; j < f; j++) {
                unsigned x = (unsigned)j, x3 = gf_mul(gf_mul(x, x, m), x, m);
                int tr = gf_trace(gf_mul(u, x, m) ^ gf_mul(w, x3, m), m);
                S->a[(size_t)row * f + j] = (int8_t)(tr ? -1 : 1);
            }
    return 1;
}
void signmat_clear(signmat *S) { free(S->a); memset(S, 0, sizeof *S); }

void signmat_check(const signmat *S, signcheck *c, double cdel)
{
    memset(c, 0, sizeof *c);
    int n = S->n, f = S->f;
    c->ok2 = 1; c->ok4 = 1;
    for (int j = 0; j < f; j++) for (int k = j; k < f; k++) {
        long s = 0; for (int i = 0; i < n; i++) s += S->a[(size_t)i * f + j] * S->a[(size_t)i * f + k];
        if (s != (j == k ? n : 0)) c->ok2 = 0;
    }
    for (int j1 = 0; j1 < f; j1++) for (int j2 = j1; j2 < f; j2++) for (int j3 = j2; j3 < f; j3++) for (int j4 = j3; j4 < f; j4++) {
        long s = 0;
        for (int i = 0; i < n; i++) { const int8_t *r = S->a + (size_t)i * f; s += r[j1] * r[j2] * r[j3] * r[j4]; }
        int paired = (j1 == j2 && j3 == j4) || (j1 == j3 && j2 == j4) || (j1 == j4 && j2 == j3);
        if (s != (paired ? n : 0)) c->ok4 = 0;
        c->tuples++;
    }
    /* random vectors: second moment n|v|^2 exactly, fourth moment n(3|v|^4 - 2 sum v^4) <= 3n|v|^4 */
    uint64_t seed = 99;
    double *v = malloc(sizeof(double) * (size_t)f);
    for (int it = 0; it < 50; it++) {
        double n2 = 0, s4 = 0, m2 = 0, m4 = 0;
        for (int j = 0; j < f; j++) { v[j] = (double)(rng_below(&seed, 2001)) / 1000.0 - 1; n2 += v[j] * v[j]; s4 += pow(v[j], 4); }
        for (int i = 0; i < n; i++) { double d = 0; for (int j = 0; j < f; j++) d += S->a[(size_t)i * f + j] * v[j]; m2 += d * d; m4 += d * d * d * d; }
        double dev = fabs(m2 - n * n2) / (n * n2 + 1e-300), rat = m4 / (3 * n * n2 * n2 + 1e-300);
        if (dev > c->maxdev2) c->maxdev2 = dev;
        if (rat > c->maxratio4) c->maxratio4 = rat;
        (void)s4;
    }
    free(v);
    /* (5.3): deleting at most c n rows keeps the columns independent */
    int del = (int)floor(cdel * n);
    c->deleted = del;
    uint32_t P = 2147483647u;
    uint32_t *A = malloc(sizeof(uint32_t) * (size_t)(n - del) * (size_t)f);
    for (int i = del; i < n; i++) for (int j = 0; j < f; j++) A[(size_t)(i - del) * f + j] = S->a[(size_t)i * f + j] > 0 ? 1 : P - 1;
    c->rank_after_delete = rank_modp(A, n - del, f, P);
    free(A);
}

/* sigma_d(X + Z 1) = sum_k C(d,k) sigma_k(X) Z^(d-k) over F_p, p > n */
static void esym(const uint64_t *x, int n, uint64_t p, uint64_t *e)
{
    for (int d = 0; d <= n; d++) e[d] = d == 0;
    for (int i = 0; i < n; i++) for (int d = i + 1; d >= 1; d--) e[d] = (e[d] + mulmod(e[d - 1], x[i], p)) % p;
}
int sigma_check(int n, uint64_t p, int trials)
{
    if (n > 60 || p <= (uint64_t)n) return -1;
    uint64_t x[64], y[64], e[65], ey[65], C[65][65];
    for (int a = 0; a <= n; a++) for (int b = 0; b <= a; b++) C[a][b] = (b == 0 || b == a) ? 1 : (C[a - 1][b - 1] + C[a - 1][b]) % p;
    int fails = 0; uint64_t seed = 7;
    for (int t = 0; t < trials; t++) {
        uint64_t Z = rng_below(&seed, p);
        for (int i = 0; i < n; i++) { x[i] = rng_below(&seed, p); y[i] = (x[i] + Z) % p; }
        esym(x, n, p, e); esym(y, n, p, ey);
        for (int d = 0; d <= n; d++) {
            uint64_t lhs = mulmod(ey[d], invmod(C[n][d], p), p), rhs = 0;
            for (int k = 0; k <= d; k++) rhs = (rhs + mulmod(mulmod(C[d][k], mulmod(e[k], invmod(C[n][k], p), p), p), powmod(Z, (uint64_t)(d - k), p), p)) % p;
            if (lhs != rhs) fails++;
        }
    }
    return fails;
}

/* monomials of S = k[x_1..x_n]/(x_i^q) in degree d, encoded base q */
typedef struct { long n; uint64_t *k; } mlist;
static void mrec(mlist *L, int n, int q, int i, int left, uint64_t key, uint64_t qp, long *cap)
{
    if (i == n) { if (left) return; if (L->n == *cap) { *cap *= 2; L->k = realloc(L->k, sizeof(uint64_t) * (size_t)*cap); } L->k[L->n++] = key; return; }
    int rest = (n - i - 1) * (q - 1);
    for (int e = 0; e < q && e <= left; e++) { if (left - e > rest) continue; mrec(L, n, q, i + 1, left - e, key + (uint64_t)e * qp, qp * (uint64_t)q, cap); }
}
static int kcmp(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static long mfind(const mlist *L, uint64_t key) { long lo = 0, hi = L->n - 1; while (lo <= hi) { long mid = (lo + hi) / 2; if (L->k[mid] == key) return mid; if (L->k[mid] < key) lo = mid + 1; else hi = mid - 1; } return -1; }

int koszul_freeness(const signmat *S, int q, uint32_t p, int Dmax, long maxdim, double c, koszul_res *r, char *err, int errlen)
{
    memset(r, 0, sizeof *r);
    int n = S->n, f = S->f;
    double lq = log((double)q) * n;
    if (lq > 63 * log(2.0)) { snprintf(err, errlen, "q^n too large for the monomial encoding (n = %d, q = %d)", n, q); return 0; }
    if (Dmax > 60) Dmax = 60;
    r->n = n; r->f = f; r->q = q; r->Dmax = Dmax;
    r->paper_D = (int)floor(c * n * q);
    /* Hilbert series of S and (1 - z)^f H_S */
    double hs[64] = { 0 };
    for (int d = 0; d <= Dmax; d++) { /* number of exponent vectors in [0,q-1]^n summing to d */
        double s = 0;
        for (int k = 0; k <= n && k * q <= d; k++) {
            double a = lgamma(n + 1) - lgamma(k + 1) - lgamma(n - k + 1), b = lgamma(d - k * q + n) - lgamma(n) - lgamma(d - k * q + 1);
            s += (k % 2 ? -1 : 1) * exp(a + b);
        }
        hs[d] = floor(s + 0.5);
    }
    for (int d = 0; d <= Dmax; d++) {
        double h = 0, bin = 1;
        for (int k = 0; k <= d && k <= f; k++) { h += (k % 2 ? -1 : 1) * bin * hs[d - k]; bin = bin * (f - k) / (k + 1); }
        r->hilb[d] = (long)h;
        r->dimS[d] = (long)hs[d];
    }
    mlist prev = { 0, NULL }, cur = { 0, NULL };
    long cap = 16; prev.k = malloc(sizeof(uint64_t) * (size_t)cap); prev.k[prev.n++] = 0;
    r->dimQ[0] = 1; r->free_through = 0; r->tested = 0;
    if (r->hilb[0] != 1) { r->free_through = -1; }
    for (int d = 1; d <= Dmax; d++) {
        long ccap = 16; cur.n = 0; cur.k = malloc(sizeof(uint64_t) * (size_t)ccap);
        mrec(&cur, n, q, 0, d, 0, 1, &ccap);
        qsort(cur.k, (size_t)cur.n, sizeof(uint64_t), kcmp);
        if (cur.n > maxdim || cur.n == 0) { free(cur.k); break; }
        /* image of S_{d-1}^f -> S_d spanned by E_j * m for monomials m of degree d-1 */
        echelon e; echelon_init(&e, (int)cur.n, p);
        uint32_t *v = malloc(sizeof(uint32_t) * (size_t)cur.n);
        for (long a = 0; a < prev.n && e.rank < cur.n; a++) for (int j = 0; j < f && e.rank < cur.n; j++) {
            memset(v, 0, sizeof(uint32_t) * (size_t)cur.n);
            uint64_t key = prev.k[a], qp = 1;
            for (int i = 0; i < n; i++, qp *= (uint64_t)q) {
                int ex = (int)((key / qp) % (uint64_t)q);
                if (ex + 1 >= q) continue;
                long idx = mfind(&cur, key + qp);
                if (idx < 0) continue;
                int8_t s = S->a[(size_t)i * f + j];
                v[idx] = (v[idx] + (s > 0 ? 1u : p - 1u)) % p;
            }
            echelon_add(&e, v);
        }
        free(v);
        r->dimQ[d] = cur.n - e.rank;
        echelon_clear(&e);
        r->tested = d;
        if (r->free_through == d - 1 && r->dimQ[d] == r->hilb[d] && r->hilb[d] >= 0) r->free_through = d;
        free(prev.k); prev = cur; cur.k = NULL;
    }
    free(prev.k);
    return 1;
}

void polar_report(FILE *o, int f, int Q, int reps, int q, int Dmax, double cdel)
{
    signmat S; char err[200];
    if (!signmat_build(&S, f, Q, reps, err, sizeof err)) { fprintf(o, "%s\n", err); return; }
    fprintf(o, "== Lemma 5.2  sign matrix from the binary BCH sample space ==\n");
    fprintf(o, "  F_Q with Q = %d = 2^%d; columns x = 0..%d in F_Q; rows (u, w) in F_Q^2 repeated %d time(s): n = %d rows\n", Q, S.m, f - 1, reps, S.n);
    fprintf(o, "  entry (-1)^Tr(u x + w x^3), Tr: F_Q -> F_2.  First rows:\n");
    for (int i = 0; i < S.n && i < 6; i++) { fprintf(o, "    "); for (int j = 0; j < f && j < 24; j++) fprintf(o, "%c", S.a[(size_t)i * f + j] > 0 ? '+' : '-'); fprintf(o, "%s\n", f > 24 ? " …" : ""); }
    signcheck c; signmat_check(&S, &c, cdel);
    fprintf(o, "  (5.1) second moment: A^T A = n I exactly (pairwise column products): %s\n", c.ok2 ? "ok" : "FAIL");
    fprintf(o, "  (5.1) fourth moment: every 4-wise column product is n when indices pair up, else 0 (%ld multisets): %s\n", c.tuples, c.ok4 ? "ok" : "FAIL");
    fprintf(o, "        hence sum_i (a_i v)^4 = n(3|v|^4 - 2 sum v_j^4) <= 3n|v|^4; on 50 random v: max ratio to 3n|v|^4 = %.4f, second-moment error %.2g\n", c.maxratio4, c.maxdev2);
    fprintf(o, "  (5.3) deleting the first floor(c n) = %d rows (c = %g): rank of the rest = %d of %d columns\n", c.deleted, cdel, c.rank_after_delete, f);
    int sf = sigma_check(S.n < 60 ? S.n : 12, 1000003, 20);
    fprintf(o, "\n== Section 5.1  averaged products sigma_d commute with translation ==\n");
    fprintf(o, "  sigma_d(X + Z 1) = sum_k C(d,k) sigma_k(X) Z^(d-k) over F_p (p = 1000003, n = %d, all d, 20 random points): %s\n", S.n < 60 ? S.n : 12, sf == 0 ? "ok" : "FAIL");
    koszul_res r;
    fprintf(o, "\n== Lemma 5.4  simultaneous freeness for linear forms (Koszul complex) ==\n");
    if (!koszul_freeness(&S, q, 1000003, Dmax, 4000, 1e-4, &r, err, sizeof err)) fprintf(o, "  %s\n", err);
    else {
        fprintf(o, "  S = F_p[x_1..x_%d]/(x_i^%d), E_j = sum_i a_ij x_i (j = 1..%d), p = 1000003\n", r.n, q, r.f);
        fprintf(o, "  %-18s", "degree d"); for (int d = 0; d <= r.tested; d++) fprintf(o, " %7d", d); fprintf(o, "\n");
        fprintf(o, "  %-18s", "dim S_d"); for (int d = 0; d <= r.tested; d++) fprintf(o, " %7ld", r.dimS[d]); fprintf(o, "\n");
        fprintf(o, "  %-18s", "dim (S/E)_d"); for (int d = 0; d <= r.tested; d++) fprintf(o, " %7ld", r.dimQ[d]); fprintf(o, "\n");
        fprintf(o, "  %-18s", "[z^d](1-z)^f H_S"); for (int d = 0; d <= r.tested; d++) fprintf(o, " %7ld", r.hilb[d]); fprintf(o, "\n");
        fprintf(o, "  free through degree %d (tested up to %d);  the lemma guarantees floor(c n q) = %d with c = 10^-4\n", r.free_through, r.tested, r.paper_D);
    }
    signmat_clear(&S);
}
