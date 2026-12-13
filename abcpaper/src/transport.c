/* transport.c — see transport.h */
#include "transport.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void binom_bn(bn *r, long n, long k) { bn_set_u64(r, 1); if (k < 0 || k > n) { bn_set_u64(r, 0); return; } for (long i = 0; i < k; i++) { bn_mul_i64(r, r, n - i); bn_divmod_u32(r, r, (uint32_t)(i + 1)); } }

/* Phi for nodes x0 + j: row (j, h), column d: C(d, h) (x0 + j)^(d - h) */
static void phi_matrix(rat *A, int m, int nu, long x0)
{
    int N = m * nu;
    for (int j = 0; j < m; j++) for (int h = 0; h < nu; h++) for (int d = 0; d < N; d++) {
        rat *e = &A[(j * nu + h) * N + d];
        bn c = BN_INIT, pw = BN_INIT;
        binom_bn(&c, d, h);
        if (d >= h) { bn_set_i64(&pw, x0 + j); bn_pow(&pw, &pw, (unsigned long)(d - h)); bn_mul(&c, &c, &pw); } else bn_set_u64(&c, 0);
        rat_set_bn(e, &c);
        bn_clear(&c); bn_clear(&pw);
    }
}
static int mat_inv(rat *inv, const rat *A, int N)
{
    rat *M = malloc(sizeof(rat) * (size_t)N * (size_t)(2 * N));
    for (int i = 0; i < N; i++) for (int j = 0; j < 2 * N; j++) { rat_init(&M[i * 2 * N + j]); if (j < N) rat_set(&M[i * 2 * N + j], &A[i * N + j]); else rat_set_i64(&M[i * 2 * N + j], i == j - N, 1); }
    rat f; rat_init(&f); int ok = 1;
    for (int c = 0; c < N && ok; c++) {
        int piv = -1; for (int r = c; r < N; r++) if (!rat_is_zero(&M[r * 2 * N + c])) { piv = r; break; }
        if (piv < 0) { ok = 0; break; }
        if (piv != c) for (int j = 0; j < 2 * N; j++) { rat t = M[c * 2 * N + j]; M[c * 2 * N + j] = M[piv * 2 * N + j]; M[piv * 2 * N + j] = t; }
        rat inv0; rat_init(&inv0); rat_set_i64(&inv0, 1, 1); rat_div(&inv0, &inv0, &M[c * 2 * N + c]);
        for (int j = 0; j < 2 * N; j++) rat_mul(&M[c * 2 * N + j], &M[c * 2 * N + j], &inv0);
        rat_clear(&inv0);
        for (int r = 0; r < N; r++) {
            if (r == c || rat_is_zero(&M[r * 2 * N + c])) continue;
            rat_set(&f, &M[r * 2 * N + c]);
            for (int j = 0; j < 2 * N; j++) { rat t; rat_init(&t); rat_mul(&t, &f, &M[c * 2 * N + j]); rat_sub(&M[r * 2 * N + j], &M[r * 2 * N + j], &t); rat_clear(&t); }
        }
    }
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) rat_set(&inv[i * N + j], &M[i * 2 * N + N + j]);
    for (int i = 0; i < N * 2 * N; i++) rat_clear(&M[i]);
    free(M); rat_clear(&f);
    return ok;
}
static void mat_mul(rat *C, const rat *A, const rat *B, int N)
{
    rat *T = malloc(sizeof(rat) * (size_t)N * (size_t)N); rat t; rat_init(&t);
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        rat_init(&T[i * N + j]);
        for (int k = 0; k < N; k++) { if (rat_is_zero(&A[i * N + k]) || rat_is_zero(&B[k * N + j])) continue; rat_mul(&t, &A[i * N + k], &B[k * N + j]); rat_add(&T[i * N + j], &T[i * N + j], &t); }
    }
    for (int i = 0; i < N * N; i++) { rat_set(&C[i], &T[i]); rat_clear(&T[i]); }
    free(T); rat_clear(&t);
}
static rat *mat_new(int N) { rat *A = malloc(sizeof(rat) * (size_t)N * (size_t)N); for (int i = 0; i < N * N; i++) rat_init(&A[i]); return A; }
static void mat_free(rat *A, int N) { for (int i = 0; i < N * N; i++) rat_clear(&A[i]); free(A); }

int hermite_build(hermite *H, int m, int nu, long t, char *err, int errlen)
{
    memset(H, 0, sizeof *H);
    if (m < 1 || nu < 1 || m * nu > 40) { snprintf(err, errlen, "need m, nu >= 1 and m nu <= 40"); return 0; }
    int N = m * nu; H->m = m; H->nu = nu; H->N = N; H->t = t;
    rat *Phi = mat_new(N), *Phi_t = mat_new(N), *Pinv = mat_new(N), *tau = mat_new(N), *R = mat_new(N), *Rm = mat_new(N), *X = mat_new(N);
    phi_matrix(Phi, m, nu, 0);
    phi_matrix(Phi_t, m, nu, t);
    if (!mat_inv(Pinv, Phi, N)) { snprintf(err, errlen, "Phi not invertible"); return 0; }
    for (int dp = 0; dp < N; dp++) for (int d = 0; d < N; d++) {        /* tau_t: coefficient d' of f(X + t) */
        bn c = BN_INIT, pw = BN_INIT; binom_bn(&c, d, dp);
        if (d >= dp) { bn_set_i64(&pw, t); bn_pow(&pw, &pw, (unsigned long)(d - dp)); bn_mul(&c, &c, &pw); }
        rat_set_bn(&tau[dp * N + d], &c); bn_clear(&c); bn_clear(&pw);
    }
    mat_mul(R, Phi, tau, N); mat_mul(R, R, Pinv, N);
    /* R_-t */
    rat *taum = mat_new(N);
    for (int dp = 0; dp < N; dp++) for (int d = 0; d < N; d++) {
        bn c = BN_INIT, pw = BN_INIT; binom_bn(&c, d, dp);
        if (d >= dp) { bn_set_i64(&pw, -t); bn_pow(&pw, &pw, (unsigned long)(d - dp)); bn_mul(&c, &c, &pw); }
        rat_set_bn(&taum[dp * N + d], &c); bn_clear(&c); bn_clear(&pw);
    }
    mat_mul(Rm, Phi, taum, N); mat_mul(Rm, Rm, Pinv, N);
    mat_mul(X, R, Rm, N);
    H->ok_inv = 1;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) { rat id; rat_init(&id); rat_set_i64(&id, i == j, 1); if (rat_cmp(&X[i * N + j], &id)) H->ok_inv = 0; rat_clear(&id); }
    /* R_t Phi = Phi_t: samples at the nodes j go to samples at t + j */
    mat_mul(X, R, Phi, N);
    H->ok_shift = 1;
    for (int i = 0; i < N * N; i++) if (rat_cmp(&X[i], &Phi_t[i])) H->ok_shift = 0;
    /* denominators: lcm divides (m!)^(2 nu) */
    bn L = BN_INIT, g = BN_INIT, mf = BN_INIT; bn_set_u64(&L, 1); bn_set_u64(&mf, 1);
    for (int i = 2; i <= m; i++) bn_mul_i64(&mf, &mf, i);
    bn_pow(&mf, &mf, (unsigned long)(2 * nu));
    double maxrow = 0;
    for (int i = 0; i < N; i++) {
        double rs = 0;
        for (int j = 0; j < N; j++) {
            rat *e = &R[i * N + j];
            bn_gcd(&g, &L, &e->d); bn_divmod(&g, NULL, &e->d, &g); bn_mul(&L, &L, &g);
            if (!rat_is_zero(e)) rs += exp(bn_log(&e->n) - bn_log(&e->d));
        }
        if (rs > maxrow) maxrow = rs;
    }
    bn r = BN_INIT; bn_divmod(NULL, &r, &mf, &L); H->ok_den = bn_is_zero(&r);
    bn_sprint(H->den, sizeof H->den, &L, 60);
    /* finite places: log+ of the max entry norm at each prime dividing the denominators */
    double fin = 0;
    for (uint64_t p = 2; p <= (uint64_t)(m > 2 ? m : 2); p++) {
        if (!is_prime(p)) continue;
        int vmax = 0;
        for (int i = 0; i < N * N; i++) { if (rat_is_zero(&R[i])) continue; int v = bn_val(&R[i].d, p) - bn_val(&R[i].n, p); if (v > vmax) vmax = v; }
        fin += vmax * log((double)p);
    }
    H->loginf = maxrow > 1 ? log(maxrow) : 0; H->logfin = fin;
    H->hrow = H->loginf + fin;
    H->hbound = 10.0 * m * nu * log(2.0 + m + labs(t));
    /* Phi stays invertible mod every prime p > m: its determinant is a product of differences of nodes and factorials */
    H->ok_modp = 1;
    for (uint64_t p = (uint64_t)m + 1; p < (uint64_t)m + 60; p++) {
        if (!is_prime(p)) continue;
        /* rank of Phi mod p */
        uint64_t *A = malloc(sizeof(uint64_t) * (size_t)N * (size_t)N);
        for (int i = 0; i < N * N; i++) A[i] = bn_mod_u64(&Phi[i].n, p);
        int rank = 0;
        for (int c = 0; c < N; c++) {
            int piv = -1; for (int rr = rank; rr < N; rr++) if (A[rr * N + c]) { piv = rr; break; }
            if (piv < 0) continue;
            for (int k = 0; k < N; k++) { uint64_t tt = A[piv * N + k]; A[piv * N + k] = A[rank * N + k]; A[rank * N + k] = tt; }
            uint64_t inv = invmod(A[rank * N + c], p);
            for (int rr = 0; rr < N; rr++) { if (rr == rank || !A[rr * N + c]) continue; uint64_t f = mulmod(A[rr * N + c], inv, p); for (int k = 0; k < N; k++) A[rr * N + k] = (A[rr * N + k] + p - mulmod(f, A[rank * N + k], p)) % p; }
            rank++;
        }
        if (rank != N) H->ok_modp = 0;
        free(A);
    }
    H->R = R;
    mat_free(Phi, N); mat_free(Phi_t, N); mat_free(Pinv, N); mat_free(tau, N); mat_free(Rm, N); mat_free(X, N); mat_free(taum, N);
    bn_clear(&L); bn_clear(&g); bn_clear(&mf); bn_clear(&r);
    return 1;
}
void hermite_clear(hermite *H) { if (H->R) mat_free(H->R, H->N); memset(H, 0, sizeof *H); }
void hermite_print(FILE *o, const hermite *H, int show)
{
    fprintf(o, "== Section 7.3  Hermite interpolation and a rational change of nodes ==\n");
    fprintf(o, "  m = %d nodes 0..%d, nu = %d Taylor coefficients each: polynomials of degree < m nu = %d\n", H->m, H->m - 1, H->nu, H->N);
    fprintf(o, "  R_t = Phi tau_t Phi^-1 with t = %ld (exact rationals)\n", H->t);
    if (show) {
        int N = H->N, w = N < 8 ? N : 8;
        for (int i = 0; i < w; i++) { fprintf(o, "    ["); for (int j = 0; j < w; j++) { char b[64]; rat_sprint(b, sizeof b, &H->R[i * N + j]); fprintf(o, " %10s", b); } fprintf(o, "%s ]\n", N > w ? " …" : ""); }
        if (N > w) fprintf(o, "    …\n");
    }
    fprintf(o, "  R_t R_-t = I                                       %s\n", H->ok_inv ? "ok" : "FAIL");
    fprintf(o, "  R_t takes samples at j to samples at t + j          %s\n", H->ok_shift ? "ok" : "FAIL");
    fprintf(o, "  common denominator %s divides (m!)^(2 nu)   %s\n", H->den, H->ok_den ? "ok" : "FAIL");
    fprintf(o, "  Phi invertible modulo the primes p in (m, m + 60)  %s\n", H->ok_modp ? "ok" : "FAIL");
    fprintf(o, "  h_row(R_t) = log max row sum %.4f + finite places %.4f = %.4f  <=  10 m nu log(2 + m + |t|) = %.4f : %s\n",
            H->loginf, H->logfin, H->hrow, H->hbound, H->hrow <= H->hbound ? "yes" : "NO");
}

double box_log_size(int s, double L)
{
    double r = 0;
    for (int w = 1; w <= s; w++) r += (s + 1 - w) * log(2 * floor(exp(w * L)) + 1);
    return r;
}

static void push_move(mword *w, int row, long t)
{
    if (!t) return;
    if (w->n == w->cap) { w->cap = w->cap ? 2 * w->cap : 64; w->row = realloc(w->row, sizeof(int) * (size_t)w->cap); w->t = realloc(w->t, sizeof(long) * (size_t)w->cap); }
    w->row[w->n] = row; w->t[w->n] = t; w->n++;
}
/* word for 1 + (x_0 x_1 ... x_{len-1}) E_{i, i+len}: [e_i(x_0), word(x_1..; i+1, len-1)] */
static void word_product(mword *w, int i, const long *x, int len)
{
    if (len == 1) { push_move(w, i, x[0]); return; }
    mword B = { 0, 0, NULL, NULL };
    word_product(&B, i + 1, x + 1, len - 1);
    push_move(w, i, x[0]);
    for (int k = 0; k < B.n; k++) push_move(w, B.row[k], B.t[k]);
    push_move(w, i, -x[0]);
    for (int k = B.n - 1; k >= 0; k--) push_move(w, B.row[k], -B.t[k]);
    mword_clear(&B);
}
void mword_clear(mword *w) { free(w->row); free(w->t); memset(w, 0, sizeof *w); }
int word_for(mword *w, const long *u, int s, long M, long *check_ok)
{
    int n = s + 1;
    memset(w, 0, sizeof *w);
    /* decreasing row index: all cross terms vanish */
    for (int i = n - 2; i >= 0; i--) for (int j = i + 1; j < n; j++) {
        long v = u[i * n + j]; int wst = j - i;
        if (!v) continue;
        int sg = v < 0 ? -1 : 1; unsigned long a = (unsigned long)(v < 0 ? -v : v);
        /* base-M digits d_0 .. d_{w-2} and a final quotient: a = sum_k d_k M^k + q M^(w-1) */
        long x[16];
        for (int k = 0; k < wst; k++) {
            long d;
            if (k < wst - 1) { d = (long)(a % (unsigned long)M); a /= (unsigned long)M; } else d = (long)a;
            if (!d) continue;
            for (int r = 0; r < wst; r++) x[r] = r < k ? M : 1;
            x[k] = sg * d;          /* d M^k as a product of w integers of size <= M */
            if (k == wst - 1 && d > M) { fprintf(stderr, "abcp: entry exceeds M^w\n"); return 0; }
            word_product(w, i, x, wst);
        }
    }
    /* multiply out over the integers and compare */
    i128 P[16][16]; memset(P, 0, sizeof P); for (int i = 0; i < n; i++) P[i][i] = 1;
    for (int k = 0; k < w->n; k++) { int r = w->row[k]; for (int a = 0; a < n; a++) P[a][r + 1] += P[a][r] * w->t[k]; }
    int ok = 1;
    for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) if (P[i][j] != (i128)(i == j ? 1 : (j > i ? u[i * n + j] : 0))) ok = 0;
    *check_ok = ok;
    return 1;
}

int transport_report(FILE *o, int m, int nu, long t, int s, long M, double L, int verbose)
{
    hermite H; char err[200];
    if (!hermite_build(&H, m, nu, t, err, sizeof err)) { fprintf(o, "%s\n", err); return 1; }
    hermite_print(o, &H, verbose);
    int bad = !(H.ok_inv && H.ok_shift && H.ok_den && H.ok_modp && H.hrow <= H.hbound);
    hermite_clear(&H);
    fprintf(o, "\n== (7.3)  the box X_L of masks in G(Z) ==\n");
    double ls = box_log_size(s, L), bound = (s + 2.0) * (s + 1) * s / 6 * L + s * s * log(3.0);
    fprintf(o, "  s = %d, L = %g:  log #X_L = %.4f  <=  C(s+2,3) L + s^2 log 3 = %.4f : %s\n", s, L, ls, bound, ls <= bound + 1e-9 ? "yes" : "NO");
    fprintf(o, "\n== Section 7.4  a word for a mask: first-superdiagonal moves and commutators ==\n");
    int n = s + 1; long u[64]; uint64_t seed = 5;
    long Us = 3L * s * s * s * (1L << s), worst = 0; int allok = 1;
    for (int trial = 0; trial < 50; trial++) {
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
            long b = 1; for (int k = 0; k < j - i; k++) b *= M;
            u[i * n + j] = i == j ? 1 : (j > i ? (long)rng_below(&seed, (uint64_t)(2 * b + 1)) - b : 0);
        }
        mword w; long ok = 0;
        if (!word_for(&w, u, s, M, &ok)) { allok = 0; break; }
        if (!ok) allok = 0;
        if (w.n > worst) worst = w.n;
        if (trial == 0 && verbose) {
            fprintf(o, "  u =\n"); for (int i = 0; i < n; i++) { fprintf(o, "    ["); for (int j = 0; j < n; j++) fprintf(o, " %7ld", u[i * n + j]); fprintf(o, " ]\n"); }
            fprintf(o, "  word (%d moves e_i(t) = 1 + t E_{i,i+1}): ", w.n);
            for (int k = 0; k < w.n && k < 24; k++) fprintf(o, "e%d(%ld) ", w.row[k] + 1, w.t[k]);
            fprintf(o, "%s\n", w.n > 24 ? "…" : "");
        }
        mword_clear(&w);
    }
    fprintf(o, "  50 random masks with |u_ij| <= M^(j-i), M = %ld: every word multiplies back to u over Z: %s\n", M, allok ? "ok" : "FAIL");
    fprintf(o, "  longest word %ld moves  <=  U_s = 3 s^3 2^s = %ld : %s   (each move has |t| <= M)\n", worst, Us, worst <= Us ? "yes" : "NO");
    return bad || !allok || worst > Us;
}
