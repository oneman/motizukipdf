/*
 * abcdemo — a small, self-contained demo of the ideas in "The abc conjecture"
 * (OpenAI, 11 December 2026), set beside the IUT route.
 *
 *   abcdemo triple A B [--E k]   one triple: radical, quality, the E-grouping of
 *                                 (4.3) and the arithmetic saving of Sections 1.6/4.3
 *   abcdemo search N [--q Q] [--top K] [--eta H] [--json]
 *                                 every primitive a+b=c with c <= N and quality >= Q,
 *                                 plus the census of exceptional ranges (Theorem D)
 *   abcdemo family J              1 + (3^m - 1) = 3^m, m = 2^j: why exponent 1 fails
 *   abcdemo frey A B              the Frey–Hellegouarch curve y^2 = x(x-a)(x+b), the
 *                                 object IUT works with (Szpiro form of abc)
 *   abcdemo witt P S [N]          Witt vectors W_s(F_p) and the integer map Z/p^s -> W_s(F_p)
 *   abcdemo tower                 the size of the threshold tow_6(10^15 N) in Theorem A
 *   abcdemo tour [A B] [--no-pause]  a guided walk through all of the above
 *
 * Everything is exact integer arithmetic on 64-bit numbers (c < 2^63);
 * logarithms are natural logs printed as doubles.
 */
#include "arith.h"
#include "witt.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

typedef unsigned long long ull;

static int g_pause = 1;

static void pause_here(const char *next)
{
    if (!g_pause || !isatty(0) || !isatty(1)) { putchar('\n'); return; }
    printf("\n  [Enter: %s]  ", next);
    fflush(stdout);
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {}
    putchar('\n');
}

static void rule(const char *title)
{
    printf("\n== %s ", title);
    for (int i = (int)strlen(title); i < 72; i++) putchar('=');
    putchar('\n');
}

static int parse_u64(const char *s, uint64_t *out)
{
    char *end; errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (*s == '-' || *end || end == s) return 0;
    *out = v; return 1;
}

/* ------------------------------------------------------------------ triple */

typedef struct {
    uint64_t x[3];          /* a, b, c with a <= b */
    factors f[3];
    uint64_t rad;
    double H, R, q;         /* H = log c, R = log rad(abc), q = H / R */
} triple;

static int make_triple(uint64_t a, uint64_t b, triple *t)
{
    if (a == 0 || b == 0) { fprintf(stderr, "a and b must be positive\n"); return 0; }
    if (a > b) { uint64_t s = a; a = b; b = s; }
    if (b > (1ULL << 63) - a) { fprintf(stderr, "c = a + b must be below 2^63\n"); return 0; }
    if (gcd64(a, b) != 1) { fprintf(stderr, "a and b must be coprime (gcd = %llu)\n", (ull)gcd64(a, b)); return 0; }
    t->x[0] = a; t->x[1] = b; t->x[2] = a + b;
    t->rad = 1;
    for (int i = 0; i < 3; i++) { factor(t->x[i], &t->f[i]); }
    long double r = 1;
    for (int i = 0; i < 3; i++) r *= (long double)radical_f(&t->f[i]);
    t->R = (double)logl(r);
    t->rad = r < 1.8e19L ? (uint64_t)r : 0;     /* 0 = does not fit; R is still exact enough */
    t->H = log((double)t->x[2]);
    t->q = t->R > 0 ? t->H / t->R : INFINITY;
    return 1;
}

/* (4.3): x = prod_{e=1}^{E} G_e^e; a prime of exponent qE + r' puts p^q in G_E and,
 * if r' > 0, one p in G_{r'}.  Returns sum_e log G_e. */
static double egroup(const factors *f, int E, long double *G /* [E+1] */)
{
    for (int e = 0; e <= E; e++) G[e] = 1;
    for (int i = 0; i < f->n; i++) {
        int k = f->e[i], qq = k / E, r = k % E;
        for (int j = 0; j < qq; j++) G[E] *= (long double)f->p[i];
        if (r > 0) G[r] *= (long double)f->p[i];
    }
    double s = 0;
    for (int e = 1; e <= E; e++) s += (double)logl(G[e]);
    return s;
}

static void print_triple_head(const triple *t)
{
    const char *nm[3] = { "a", "b", "c" };
    printf("  %llu + %llu = %llu\n\n", (ull)t->x[0], (ull)t->x[1], (ull)t->x[2]);
    for (int i = 0; i < 3; i++) {
        char buf[512]; sprint_factors(buf, sizeof buf, &t->f[i]);
        printf("  %s = %-22llu = %s\n", nm[i], (ull)t->x[i], buf);
    }
    if (t->rad) printf("\n  rad(abc) = %llu   (each prime counted once)\n", (ull)t->rad);
    else        printf("\n  rad(abc) > 2^64   (each prime counted once)\n");
    printf("  H = log c        = %.6f\n", t->H);
    printf("  R = log rad(abc) = %.6f\n", t->R);
    printf("  quality q = H/R  = %.6f   %s\n", t->q,
           t->q > 1 ? "(c > rad(abc): an \"abc hit\")" : "(c <= rad(abc): the usual case)");
    if (t->q > 1) {
        printf("  this triple needs exponent 1+eps with eps >= %.6f (or a multiplier K_eps)\n", t->q - 1);
        printf("  it is exceptional at every level eta <= 1 - R/H = %.6f   (R <= (1-eta) H)\n", 1 - t->R / t->H);
    }
}

static void print_saving(const triple *t, int E)
{
    const char *nm[3] = { "a", "b", "c" };
    printf("\n  E-grouping (4.3) with E = %d: each entry x = prod_e G_{x,e}^e\n", E);
    double sumG = 0, savE = 0;
    for (int i = 0; i < 3; i++) {
        long double G[64];
        sumG += egroup(&t->f[i], E, G);
        printf("    %s:", nm[i]);
        for (int e = 1; e <= E; e++) {
            printf("  G_%d = %-10.0Lf", e, G[e]);
            savE += 0.5 * (e - 1) * (double)logl(G[e]);
        }
        putchar('\n');
    }
    printf("    sum log G = %.4f   <=   R + 3H/E = %.4f   %s\n", sumG, t->R + 3 * t->H / E,
           sumG <= t->R + 3 * t->H / E + 1e-9 ? "ok" : "VIOLATED");

    double la = log((double)t->x[0]), lb = log((double)t->x[1]), lc = t->H;
    double inf = (t->H + la) / 2;
    double fin = (la + lb + lc - t->R) / 2;
    printf("\n  The arithmetic saving (Sections 1.6 and 4.3), per unit of T:\n");
    printf("    at infinity, the probe for a costs   (H + log a)/2              = %10.4f\n", inf);
    printf("    at the primes, the divisible probe   (log a + log b + log c - R)/2 = %10.4f\n", fin);
    printf("      (with the E-grouping actually used: sum (e-1)/2 log G_{x,e}   = %10.4f)\n", savE);
    printf("    net  = inf - fin  = %.4f   ~  (R - H)/2 + O(1) = %.4f\n", inf - fin, (t->R - t->H) / 2);
    printf("    The log a terms cancel, even for a = 1.  ");
    if (inf - fin < 0)
        printf("Here the net is NEGATIVE: one common\n    row would break the product formula, so the probes must differ (Theorem 2.1).\n");
    else
        printf("Here the net is >= 0: no contradiction from\n    this triple alone (it is not exceptional).\n");
}

static int cmd_triple(int argc, char **argv)
{
    uint64_t a, b; int E = 6;
    if (argc < 2 || !parse_u64(argv[0], &a) || !parse_u64(argv[1], &b)) { fprintf(stderr, "usage: abcdemo triple A B [--E k]\n"); return 1; }
    for (int i = 2; i + 1 < argc; i++) if (!strcmp(argv[i], "--E")) E = atoi(argv[++i]);
    if (E < 1 || E > 60) E = 3;
    triple t; if (!make_triple(a, b, &t)) return 1;
    rule("one abc triple");
    print_triple_head(&t);
    print_saving(&t, E);
    return 0;
}

/* ------------------------------------------------------------------ search */

typedef struct { uint32_t a, b, c; double q; } hit;
static int by_q_desc(const void *x, const void *y) { double d = ((const hit *)y)->q - ((const hit *)x)->q; return (d > 0) - (d < 0); }
static uint32_t *g_rad;
static int by_rad(const void *x, const void *y) { uint32_t u = g_rad[*(const uint32_t *)x], v = g_rad[*(const uint32_t *)y]; return (u > v) - (u < v); }

static int cmd_search(int argc, char **argv)
{
    uint64_t N; double Q = 1.4, eta = -1; int top = 20, json = 0;
    if (argc < 1 || !parse_u64(argv[0], &N) || N < 2 || N > 100000000ULL) { fprintf(stderr, "usage: abcdemo search N [--q Q] [--top K] [--eta H] [--json]   (2 <= N <= 1e8)\n"); return 1; }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--q") && i + 1 < argc) Q = atof(argv[++i]);
        else if (!strcmp(argv[i], "--top") && i + 1 < argc) top = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--eta") && i + 1 < argc) eta = atof(argv[++i]);
        else if (!strcmp(argv[i], "--json")) json = 1;
    }
    if (Q < 1) Q = 1;
    /* radical sieve */
    uint32_t *rad = malloc((N + 1) * sizeof *rad), *ord = malloc(N * sizeof *ord);
    if (!rad || !ord) { fprintf(stderr, "out of memory\n"); return 1; }
    for (uint64_t i = 0; i <= N; i++) rad[i] = 1;
    for (uint64_t p = 2; p <= N; p++) if (rad[p] == 1) for (uint64_t m = p; m <= N; m += p) rad[m] *= (uint32_t)p;
    for (uint64_t i = 0; i < N; i++) ord[i] = (uint32_t)(i + 1);
    g_rad = rad; qsort(ord, N, sizeof *ord, by_rad);

    size_t cap = 1024, n = 0; hit *H = malloc(cap * sizeof *H);
    long hits1 = 0;      /* q > 1 */
    for (uint64_t c = 2; c <= N; c++) {
        /* need rad(a) rad(b) rad(c) <= c^(1/Q); with q > 1 at the least */
        double lim = pow((double)c, 1.0 / Q) / rad[c];
        double lim1 = (double)c / rad[c];
        double L = lim1;                      /* scan wide enough to count all hits q > 1 */
        if (L < 2) continue;                  /* rad(a) rad(b) >= 1 ... need < L */
        for (uint64_t k = 0; k < N; k++) {
            uint32_t a = ord[k];
            if (rad[a] >= L) break;
            if (2ULL * a > c) continue;
            uint64_t b = c - a;
            if (gcd64(a, c) != 1) continue;
            double r = (double)rad[a] * rad[b] * rad[c];
            if (r >= (double)c) continue;
            hits1++;
            if ((double)rad[a] * rad[b] > lim) continue;
            double q = log((double)c) / log(r);
            if (q < Q) continue;
            if (n == cap) { cap *= 2; H = realloc(H, cap * sizeof *H); }
            H[n++] = (hit){ a, (uint32_t)b, (uint32_t)c, q };
        }
    }
    qsort(H, n, sizeof *H, by_q_desc);

    if (json) {
        printf("{\"N\": %llu, \"qmin\": %.4f, \"hits_q_gt_1\": %ld, \"count\": %zu, \"triples\": [", (ull)N, Q, hits1, n);
        for (size_t i = 0; i < n && (int)i < top; i++) {
            printf("%s\n  {\"a\": %u, \"b\": %u, \"c\": %u, \"rad\": %llu, \"q\": %.6f}", i ? "," : "",
                   H[i].a, H[i].b, H[i].c, (ull)rad[H[i].a] * rad[H[i].b] * rad[H[i].c], H[i].q);
        }
        printf("\n]}\n");
        free(rad); free(ord); free(H);
        return 0;
    }

    rule("search");
    printf("  primitive a + b = c, a <= b, c <= %llu\n", (ull)N);
    printf("  abc hits (c > rad(abc), q > 1): %ld\n", hits1);
    printf("  triples with quality q >= %.3f: %zu   (showing %d)\n\n", Q, n, top);
    printf("  %4s  %10s %10s %10s  %12s  %8s  %s\n", "#", "a", "b", "c", "rad(abc)", "q", "c factored");
    for (size_t i = 0; i < n && (int)i < top; i++) {
        factors f; char fb[256]; factor(H[i].c, &f); sprint_factors(fb, sizeof fb, &f);
        printf("  %4zu  %10u %10u %10u  %12llu  %8.5f  %s\n", i + 1, H[i].a, H[i].b, H[i].c,
               (ull)rad[H[i].a] * rad[H[i].b] * rad[H[i].c], H[i].q, fb);
    }

    if (eta > 0 && eta < 1) {
        double qe = 1 / (1 - eta);
        printf("\n  Exceptional at level eta = %.3f means R <= (1-eta) H, i.e. q >= %.4f.\n", eta, qe);
        printf("  Theorem D counts the ranges I_j = [2^(2^j), 2^(2^(j+1))) that contain one.\n\n");
        int jmax = 0; while ((1ULL << (jmax + 1)) < 64 && pow(2, pow(2, jmax + 1)) <= (double)N) jmax++;
        for (int j = 0; j <= jmax + 1 && j < 6; j++) {
            double lo = pow(2, pow(2, j)), hi = pow(2, pow(2, j + 1));
            long cnt = 0; uint32_t best = 0; double bq = 0;
            for (size_t i = 0; i < n; i++) if (H[i].q >= qe && H[i].c >= lo && H[i].c < hi) { cnt++; if (H[i].q > bq) { bq = H[i].q; best = (uint32_t)i; } }
            printf("    I_%d = [2^%-2.0f, 2^%-2.0f)%s : %5ld exceptional triple(s)", j, pow(2, j), pow(2, j + 1),
                   hi - 1 > (double)N ? " (cut at N)" : "           ", cnt);
            if (cnt) printf("   best %u + %u = %u, q = %.4f", H[best].a, H[best].b, H[best].c, H[best].q);
            putchar('\n');
        }
        printf("\n  (The search only lists q >= %.3f; lower --q to see every exceptional triple.)\n", Q);
        printf("  Theorem D: the number of exceptional j is at most exp(exp(exp(C/eta))), C = 10^12.\n");
        printf("  It bounds HOW MANY ranges, never WHERE the last one is; Theorem A does that.\n");
    }
    free(rad); free(ord); free(H);
    return 0;
}

/* ------------------------------------------------------------------ family */

static int cmd_family(int argc, char **argv)
{
    int J = argc > 0 ? atoi(argv[0]) : 8;
    if (J < 1) J = 1;
    if (J > 60) J = 60;
    rule("why exponent one fails: 1 + (3^m - 1) = 3^m, m = 2^j");
    printf("  By repeated squaring 2^(j+2) | 3^(2^j) - 1, so rad(abc) <= 3 (3^m - 1) / 2^(j+1)\n");
    printf("  and c / rad(abc) >= 2^(j+1) / 3, which is unbounded (Introduction, p. 1).\n\n");
    printf("  %3s %6s  %8s  %22s  %14s  %14s\n", "j", "m", "v2(b)", "c = 3^m", "c/rad(abc)", "bound 2^(j+1)/3");
    for (int j = 1; j <= J; j++) {
        uint64_t m = 1ULL << j;
        /* v2(3^m - 1) via wrap-around arithmetic mod 2^64 */
        uint64_t w = 1; for (uint64_t i = 0; i < m; i++) w *= 3;
        int v = 0; uint64_t d = w - 1; while (d && !(d & 1)) { d >>= 1; v++; }
        double bound = pow(2, j + 1) / 3;
        if (m <= 39) {
            uint64_t c = 1; for (uint64_t i = 0; i < m; i++) c *= 3;
            triple t; make_triple(1, c - 1, &t);
            double ratio = exp(t.H - t.R);
            printf("  %3d %6llu  %8d  %22llu  %14.4f  %14.4f   q = %.4f\n", j, (ull)m, v, (ull)c, ratio, bound, t.q);
        } else {
            printf("  %3d %6llu  %8d  %22s  %14s  %14.4f\n", j, (ull)m, v, "(> 2^64)", ">= bound", bound);
        }
        if (v != j + 2) printf("  !! expected v2 = %d\n", j + 2);
    }
    printf("\n  So no fixed constant K works with exponent exactly 1; abc asks for 1 + eps.\n");
    return 0;
}

/* ------------------------------------------------------------------ frey */

static int cmd_frey(int argc, char **argv)
{
    uint64_t a, b;
    if (argc < 2 || !parse_u64(argv[0], &a) || !parse_u64(argv[1], &b)) { fprintf(stderr, "usage: abcdemo frey A B\n"); return 1; }
    triple t; if (!make_triple(a, b, &t)) return 1;
    rule("the Frey-Hellegouarch curve (the IUT route)");
    printf("  E : y^2 = x (x - %llu)(x + %llu)       (a + b = c with a = %llu, b = %llu)\n\n",
           (ull)t.x[0], (ull)t.x[1], (ull)t.x[0], (ull)t.x[1]);
    double logD = log(16.0) + 2 * (log((double)t.x[0]) + log((double)t.x[1]) + t.H);
    printf("  discriminant  Delta = 16 (abc)^2,   log|Delta| = %.4f\n", logD);
    printf("  c4 = 16(a^2 + ab + b^2) is prime to every odd p | abc, so the model is minimal there\n\n");
    printf("  %10s  %8s  %10s  %s\n", "p | abc", "ord_p", "ord_p(q)", "reduction");
    double logq = 0, logN = 0;
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < t.f[i].n; k++) {
            uint64_t p = t.f[i].p[k]; int e = t.f[i].e[k];
            if (p == 2) { printf("  %10llu  %8d  %10s  %s\n", (ull)p, e, "-", "at 2: depends on a, b mod 16 (minimal model divides Delta by <= 2^12)"); continue; }
            printf("  %10llu  %8d  %10d  %s\n", (ull)p, e, 2 * e, "multiplicative (a node): Tate curve, ord_p(q) = ord_p(Delta)");
            logq += 2 * e * log((double)p); logN += log((double)p);
        }
    printf("\n  odd part:  log q (sum of ord_p(q) log p) = %.4f   log N_odd (each p once) = %.4f\n", logq, logN);
    if (logN > 0) printf("  ratio log q / log N_odd = %.4f   (Szpiro's conjecture: <= 6 + eps up to a constant)\n", logq / logN);
    printf("\n  IUT's target (IUT IV, Cor. 2.3; via III, Cor. 3.12, the disputed step) is an\n"
           "  inequality of this Szpiro shape for the q-parameters at the bad places:\n"
           "  log q is bounded by about 6(1+eps) times the conductor term. Since ord_p(q) = 2 ord_p(abc),\n"
           "  that bound turns back into c <= K rad(abc)^(1+eps').\n"
           "  The OpenAI paper never builds this curve: it works with a + b = c directly (P^1 minus 0,1,oo).\n");
    return 0;
}

/* ------------------------------------------------------------------ witt */

static int cmd_witt(int argc, char **argv)
{
    uint64_t p = 3, n = 0; int s = 2, have_n = 0;
    if (argc >= 1 && !parse_u64(argv[0], &p)) p = 3;
    if (argc >= 2) s = atoi(argv[1]);
    if (argc >= 3 && parse_u64(argv[2], &n)) have_n = 1;
    if (!witt_ok(p, s)) { fprintf(stderr, "need a prime p and 1 <= s <= 8 with p^(s+1) < 4e18\n"); return 1; }
    uint64_t q = 1; for (int i = 0; i < s; i++) q *= p;
    rule("Witt vectors W_s(F_p) (paper, Sections 2.1 and 2.3)");
    printf("  p = %llu, s = %d, P = p^(s-1) = %llu.  Slots X_0 .. X_%d, slot j has weight p^j.\n", (ull)p, s, (ull)(q / p), s - 1);
    printf("  Ghost components w_j(X) = sum_{i<=j} p^i X_i^(p^(j-i)) are additive and multiplicative;\n");
    printf("  the slots of a sum or product are solved from  p^j F_j = C_j - sum_{i<j} p^i F_i^(p^(j-i)).\n\n");
    if (s >= 2) {
        printf("  Length two, the carry the paper writes out (p. 9):\n");
        printf("    (z + D)_1 = z_1 + D_1 - sum_{a=1}^{p-1} (C(p,a)/p) z_0^(p-a) D_0^a\n");
        printf("  so slot 1 (weight p) picks up terms of weight 1 in the increment D_0.\n\n");
    }
    printf("  The integer map n -> n*1 (add 1 to itself n times, Witt addition):\n");
    uint64_t show = q <= 27 ? q : 12;
    for (uint64_t k = 0; k < show; k++) {
        witt w = witt_of_int(k, p, s); char b[128]; witt_sprint(b, sizeof b, &w);
        printf("    %4llu -> %-18s ghosts:", (ull)k, b);
        for (int j = 0; j < s; j++) printf(" %llu", (ull)witt_ghost(&w, j));
        putchar('\n');
    }
    if (show < q) printf("    ... (%llu elements in all)\n", (ull)q);
    if (have_n) {
        witt w = witt_of_int(n, p, s); char b[128]; witt_sprint(b, sizeof b, &w);
        printf("\n    %llu -> %s   (n mod p^s = %llu)\n", (ull)n, b, (ull)(n % q));
    }
    if (q <= 4096) {
        long pairs = 0;
        int ok = witt_check_iso(p, s, &pairs);
        printf("\n  Exhaustive check: the integer map Z/%llu -> W_%d(F_%llu) is a bijective ring map "
               "(%ld sums and products): %s\n", (ull)q, s, (ull)p, pairs, ok ? "yes" : "NO");
        if (!ok) return 2;
    }
    printf("\n  In the paper each digit of a triple is fed in as such a Witt vector, given a formal\n"
           "  increment D by Witt addition, and polynomials are expanded in D up to weight rho*T*P\n"
           "  (\"Witt jets\"). A second weight, the energy j p^j, keeps substitutions under control.\n");
    return 0;
}

/* ------------------------------------------------------------------ tower */

static int cmd_tower(void)
{
    rule("how big is tow_6(10^15 N)?  (Theorem A)");
    printf("  tow_0(t) = t, tow_{j+1}(t) = 2^(tow_j(t)).  For eps = 1, N = 1 + ceil(1/eps) = 2:\n\n");
    double t = 2e15;
    printf("    tow_0 = 2 x 10^15\n");
    double digits = t * log10(2.0);
    printf("    tow_1 = 2^(2 x 10^15)           has about %.3g decimal digits\n", digits);
    printf("    tow_2 = 2^(tow_1)               has about 10^(%.3g) decimal digits\n", digits);
    printf("    tow_3 .. tow_6                  four more exponentials on top of that\n\n");
    printf("  Theorem A: every primitive a + b = c has  c <= max{ tow_6(10^15 N), rad(abc)^(1+eps) }.\n");
    printf("  The largest known quality is about 1.6299 (2 + 3^10 * 109 = 23^5): far below the line.\n");
    printf("  No computer can search below the threshold, so the theorem stands or falls on its proof.\n");
    printf("  For rational eps the least multiplier K_eps is computable in principle (Section 13.2),\n"
           "  by a finite but hopelessly large search.\n");
    return 0;
}

/* ------------------------------------------------------------------ tour */

static int cmd_tour(int argc, char **argv)
{
    uint64_t a = 2, b = 6436341;
    int k = 0;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--no-pause")) g_pause = 0;
        else if (k == 0 && parse_u64(argv[i], &a)) k++;
        else if (k == 1 && parse_u64(argv[i], &b)) k++;
    }
    triple t; if (!make_triple(a, b, &t)) return 1;

    rule("1. the question");
    printf("  Three coprime positive integers with a + b = c. If c is huge, must abc have big primes?\n"
           "  abc conjecture (Masser, Oesterle 1985): for every eps > 0 there is K_eps with\n"
           "      c <= K_eps * rad(abc)^(1 + eps).\n\n");
    print_triple_head(&t);
    pause_here("why the exponent must be 1 + eps");

    char *fam[] = { "6" }; cmd_family(1, fam);
    pause_here("the paper's key idea: an arithmetic saving");

    rule("3. the arithmetic saving");
    printf("  Write H = log c, R = log rad(abc). If abc failed, there would be triples with\n"
           "  R <= (1 - eta) H at arbitrarily large, widely spaced heights. The paper builds, for each\n"
           "  triple, three integer matrices (\"probes\") from the digits of the entries.\n");
    print_saving(&t, 6);
    pause_here("why a negative net is impossible for one matrix");

    rule("4. the product formula");
    printf("  For a nonzero rational number x, the sum over all places of log|x|_v is zero:\n");
    {
        double s = log((double)t.x[2]);
        printf("    log|c|_oo = %.4f\n", s);
        for (int i = 0; i < t.f[2].n; i++) {
            double l = -t.f[2].e[i] * log((double)t.f[2].p[i]);
            printf("    log|c|_%llu = %.4f\n", (ull)t.f[2].p[i], l); s += l;
        }
        printf("    total = %.2g\n", fabs(s) < 1e-9 ? 0.0 : s);
    }
    printf("  So matrices with a common nonzero row satisfy sum_v min_l log||S_l||_v >= 0 (Section 2).\n"
           "  The probes get below zero only because each place uses a different probe: the one for a\n"
           "  at infinity, the divisible one at each prime. Theorem 2.1 says a long list of such\n"
           "  triples cannot also share one low-degree polynomial certificate G modulo large primes.\n");
    pause_here("Witt vectors, the coordinates of the certificate");

    char *w[] = { "3", "2" }; cmd_witt(2, w);
    pause_here("exceptional ranges (Theorem D)");

    char *srch[] = { "200000", "--q", "1.3", "--top", "10", "--eta", "0.25" }; cmd_search(7, srch);
    pause_here("the size of the explicit bound");

    cmd_tower();
    pause_here("the other route: IUT and the Frey curve");

    char ba[32], bb[32]; snprintf(ba, sizeof ba, "%llu", (ull)t.x[0]); snprintf(bb, sizeof bb, "%llu", (ull)t.x[1]);
    char *fr[] = { ba, bb }; cmd_frey(2, fr);

    rule("summary");
    printf("  IUT (Mochizuki, 2012; PRIMS 2021): Frey curve -> Theta-data -> Hodge theaters ->\n"
           "    log-theta lattice -> multiradial algorithm -> III Cor. 3.12 (disputed by Scholze-Stix)\n"
           "    -> Szpiro-type inequality -> abc.  No explicit constant; status contested.\n"
           "  OpenAI (11 Dec 2026, unreviewed): a + b = c directly -> probes with an arithmetic saving\n"
           "    -> Witt-jet certificates mod p -> arithmetic tensor geometry (adelic comparison)\n"
           "    -> contradiction -> abc; explicit threshold tow_6(10^15 N); also Vojta-type heights\n"
           "    on marked curves (Theorems B, C).  Outside review has only just begun.\n");
    return 0;
}

/* ------------------------------------------------------------------ main */

static void usage(void)
{
    puts("abcdemo — the abc conjecture: radicals, quality, the arithmetic saving, Witt vectors, Frey curves\n"
         "\n"
         "  abcdemo triple A B [--E k]            analyse one triple A + B = C\n"
         "  abcdemo search N [--q Q] [--top K] [--eta H] [--json]\n"
         "                                        all primitive triples with C <= N and quality >= Q\n"
         "  abcdemo family [J]                    1 + (3^m - 1) = 3^m: exponent 1 is impossible\n"
         "  abcdemo frey A B                      the Frey curve of A + B = C (the IUT route)\n"
         "  abcdemo witt [P S [N]]                Witt vectors and the integer map Z/p^s -> W_s(F_p)\n"
         "  abcdemo tower                         the size of the explicit threshold in Theorem A\n"
         "  abcdemo tour [A B] [--no-pause]       a guided walk through everything");
}

int main(int argc, char **argv)
{
    if (argc < 2) { usage(); return 1; }
    const char *c = argv[1];
    if (!strcmp(c, "triple")) return cmd_triple(argc - 2, argv + 2);
    if (!strcmp(c, "search")) return cmd_search(argc - 2, argv + 2);
    if (!strcmp(c, "family")) return cmd_family(argc - 2, argv + 2);
    if (!strcmp(c, "frey"))   return cmd_frey(argc - 2, argv + 2);
    if (!strcmp(c, "witt"))   return cmd_witt(argc - 2, argv + 2);
    if (!strcmp(c, "tower"))  return cmd_tower();
    if (!strcmp(c, "tour"))   return cmd_tour(argc - 2, argv + 2);
    usage();
    return 1;
}
