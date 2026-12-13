/* abcp — the data types and processes of "The abc conjecture" (OpenAI, 11 Dec 2026),
 * one subcommand per stage of the proof.  Everything finite is computed exactly or
 * counted; results the paper imports from its companion preprints are named, never
 * simulated.  `abcp status` lists which is which.  Run `abcp help` for the commands. */
#include "bn.h"
#include "nt.h"
#include "triple.h"
#include "witt.h"
#include "vanish.h"
#include "polar.h"
#include "unitri.h"
#include "transport.h"
#include "tensor.h"
#include "params.h"
#include "curves.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---- options: positional words and --key value pairs ---- */
typedef struct { int argc; char **argv; } args;
static const char *opt_s(args *A, const char *key, const char *def)
{
    for (int i = 0; i < A->argc - 1; i++) if (!strcmp(A->argv[i], key)) return A->argv[i + 1];
    return def;
}
static int    opt_flag(args *A, const char *key) { for (int i = 0; i < A->argc; i++) if (!strcmp(A->argv[i], key)) return 1; return 0; }
static double opt_d(args *A, const char *key, double def) { const char *s = opt_s(A, key, NULL); return s ? atof(s) : def; }
static long   opt_l(args *A, const char *key, long def) { const char *s = opt_s(A, key, NULL); return s ? atol(s) : def; }
static const char *pos(args *A, int k)          /* k-th word that is neither an option nor an option's value */
{
    int n = 0;
    for (int i = 0; i < A->argc; i++) {
        if (A->argv[i][0] == '-' && A->argv[i][1] == '-') {
            /* flags without values */
            const char *f = A->argv[i];
            if (strcmp(f, "--hypothetical") && strcmp(f, "--materialize") && strcmp(f, "--selftest") && strcmp(f, "--verbose") && strcmp(f, "--paper")) i++;
            continue;
        }
        if (!strcmp(A->argv[i], "-v")) continue;
        if (n++ == k) return A->argv[i];
    }
    return NULL;
}
static void rule(const char *title) { printf("\n==== %s ====\n", title); }

/* ---- commands ---- */
static int cmd_triple(args *A)
{
    const char *a = pos(A, 0), *b = pos(A, 1), *c = pos(A, 2);
    if (!a || !b) { fprintf(stderr, "usage: abcp triple A B [C] [--eta 0.3] [--eps e] [--E n] [--k n] [--T n] [--J0 0|1] [--hypothetical] [--materialize] [-v]\n"); return 2; }
    triple t; triple_init(&t); t.nonsum = opt_flag(A, "--hypothetical");
    char err[256];
    if (!triple_parse(&t, a, b, c, err, sizeof err)) { fprintf(stderr, "abcp: %s\n", err); triple_clear(&t); return 1; }
    triple_print(stdout, &t);
    double eta = opt_d(A, "--eta", 0.3);
    printf("exceptional at eta = %g (R <= (1 - eta) H): %s\n", eta, triple_exceptional(&t, eta) ? "yes" : "no");
    probe_run p; probe_init(&p);
    double eps = opt_d(A, "--eps", opt_flag(A, "--paper") ? 0 : 0.1);
    int E = (int)opt_l(A, "--E", 0);
    long k = opt_l(A, "--k", 4);
    int T = (int)opt_l(A, "--T", 20), J0 = (int)opt_l(A, "--J0", 0);
    int rc = 0;
    if (!probe_build(&p, &t, eta, eps, E, k, T, J0, err, sizeof err)) { fprintf(stderr, "abcp: %s\n", err); rc = 1; }
    else {
        probe_print(stdout, &p, &t, opt_flag(A, "-v") || opt_flag(A, "--verbose"));
        if (opt_flag(A, "--materialize")) {
            int m = probe_materialize(stdout, &p, &t, opt_l(A, "--max", 2000000));
            if (m == 0) printf("materialize: too large for an entry-by-entry construction (try --k 2 --T 1 --E 2)\n");
            if (m < 0) rc = 1;
        }
    }
    probe_clear(&p); triple_clear(&t);
    return rc;
}

static int cmd_search(args *A)
{
    uint64_t N = (uint64_t)opt_l(A, "--N", pos(A, 0) ? atol(pos(A, 0)) : 100000);
    double qmin = opt_d(A, "--q", 1.3), eta = opt_d(A, "--eta", 0.3);
    long top = opt_l(A, "--top", 15);
    long cap = 2000000;
    hit *h = malloc(sizeof(hit) * (size_t)cap);
    long h1 = 0, n = abc_search(N, 1.0, h, cap, &h1);
    if (n < 0) { fprintf(stderr, "abcp: N must be in 2..20000000\n"); free(h); return 1; }
    if (n > cap) n = cap;
    printf("triples a + b = c, gcd 1, c <= %llu, with rad(abc) < c: %ld\n", (unsigned long long)N, h1);
    /* sort by quality */
    for (long i = 1; i < n; i++) { hit x = h[i]; long j = i; while (j > 0 && h[j - 1].q < x.q) { h[j] = h[j - 1]; j--; } h[j] = x; }
    long nq = 0; for (long i = 0; i < n; i++) if (h[i].q >= qmin) nq++;
    printf("with quality q = log c / log rad(abc) >= %g: %ld; the best %ld:\n", qmin, nq, top < n ? top : n);
    printf("  %12s %12s %12s %12s %9s %4s\n", "a", "b", "c", "rad(abc)", "q", "j");
    for (long i = 0; i < n && i < top; i++) {
        int j = 0; while (j < 6 && log2((double)h[i].c) >= pow(2, j + 1)) j++;
        printf("  %12llu %12llu %12llu %12llu %9.6f %4d\n", (unsigned long long)h[i].a, (unsigned long long)h[i].b,
               (unsigned long long)h[i].c, (unsigned long long)h[i].rad, h[i].q, j);
    }
    /* Theorem D census: exceptional j at level eta among c <= N */
    printf("\nTheorem D census at eta = %g: j is exceptional if some triple has c in I_j = [2^(2^j), 2^(2^(j+1))) and R <= (1 - eta) H\n", eta);
    for (int j = 0; j <= 5; j++) {
        double lo = pow(2, pow(2, j)), hi = pow(2, pow(2, j + 1));
        if (lo > (double)N) break;
        long cnt = 0; double bestq = 0; hit best = { 0, 0, 0, 0, 0 };
        for (long i = 0; i < n; i++) if ((double)h[i].c >= lo && (double)h[i].c < hi && log((double)h[i].rad) <= (1 - eta) * log((double)h[i].c)) { cnt++; if (h[i].q > bestq) { bestq = h[i].q; best = h[i]; } }
        printf("  j = %d  I_j = [%.0f, %.0f)%s: %ld exceptional triples%s", j, lo, hi, hi > (double)N ? " (searched only to N)" : "", cnt, cnt ? "  e.g. " : "\n");
        if (cnt) printf("%llu + %llu = %llu, q = %.4f\n", (unsigned long long)best.a, (unsigned long long)best.b, (unsigned long long)best.c, best.q);
    }
    printf("  the paper bounds the number of exceptional j by exp exp exp(C / eta), C = 10^12; no search can confirm or test that bound.\n");
    free(h);
    return 0;
}

static int cmd_least(args *A)
{
    uint64_t X = (uint64_t)opt_l(A, "--X", pos(A, 0) ? atol(pos(A, 0)) : 100000);
    long u = opt_l(A, "--u", 1), v = opt_l(A, "--v", 2);
    hit b; double lk;
    if (!least_multiplier(X, u, v, &b, &lk)) { fprintf(stderr, "abcp: need 2 <= X <= 20000000, u, v >= 1\n"); return 1; }
    double eps = (double)u / v;
    printf("Section 13.2: least K with c <= K rad(abc)^(1 + eps), eps = %ld/%ld, over c <= %llu\n", u, v, (unsigned long long)X);
    printf("  maximiser %llu + %llu = %llu, rad = %llu, q = %.6f (compared exactly: c^v rad'^(u+v) vs c'^v rad^(u+v))\n",
           (unsigned long long)b.a, (unsigned long long)b.b, (unsigned long long)b.c, (unsigned long long)b.rad, b.q);
    printf("  K(X) = c / rad^(1+eps) = %.6g\n", exp(lk));
    printf("  Theorem A needs every c up to max{tow6(10^15 N), ...}, N = 1 + ceil(1/eps) = %ld; that threshold comes from\n", 1 + (long)ceil(1 / eps - 1e-12));
    printf("  the companion preprint [35, Appendix A] and is far beyond any search, so K(X) is a lower bound for K_eps only.\n");
    return 0;
}

static int cmd_witt(args *A)
{
    if (opt_flag(A, "--selftest")) { int f = witt_selftest(stdout, 0); printf("witt self-test: %d failures\n", f); return f != 0; }
    uint64_t p = (uint64_t)opt_l(A, "--p", 2); int s = (int)opt_l(A, "--s", 3);
    uint64_t z = (uint64_t)opt_l(A, "--z", 5); long D = opt_l(A, "--D", -1);
    return witt_report(stdout, p, s, z, D, opt_flag(A, "-v")) ? 0 : 1;
}

static int cmd_vanish(args *A)
{
    double eps = opt_d(A, "--eps", 0.009); int s = (int)opt_l(A, "--s", 2);
    uint64_t p = (uint64_t)opt_l(A, "--p", 3); long T0 = opt_l(A, "--T0", 100);
    vanish_count v; char err[256];
    if (!vanish_run(&v, eps, s, p, T0, err, sizeof err)) { fprintf(stderr, "abcp: %s\n", err); return 1; }
    vanish_print(stdout, &v);
    zero_est z; double tau = eps / (400.0 * s);
    zero_estimate(&z, s, (double)T0, tau * T0, (double)T0);
    zero_print(stdout, &z);
    return 0;
}

static int cmd_signs(args *A)
{
    polar_report(stdout, (int)opt_l(A, "--f", 4), (int)opt_l(A, "--Q", 4), (int)opt_l(A, "--reps", 1),
                 (int)opt_l(A, "--q", 2), (int)opt_l(A, "--D", 4), opt_d(A, "--cdel", 0.05));
    return 0;
}

static int cmd_unitri(args *A)
{
    uint64_t p = (uint64_t)opt_l(A, "--p", 3); int s = (int)opt_l(A, "--s", 2);
    int f = ut_checks(stdout, p, s, (int)opt_l(A, "--trials", 200), 0);
    printf("unitriangular checks: %d failures\n", f);
    packet_res r; char err[256];
    if (packet_counts(&r, p, s, (int)opt_l(A, "--q", 2), opt_d(A, "--a", 0.2), opt_d(A, "--t", 0.1), err, sizeof err)) packet_print(stdout, &r);
    else printf("packets: %s\n", err);
    return f != 0;
}

static int cmd_hermite(args *A)
{
    return transport_report(stdout, (int)opt_l(A, "--m", 3), (int)opt_l(A, "--nu", 2), opt_l(A, "--t", 5),
                            (int)opt_l(A, "--s", 3), opt_l(A, "--M", 4), opt_d(A, "--L", 10), opt_flag(A, "-v")) ? 0 : 1;
}

static int cmd_tensor(args *A)
{
    chain c; chain_build(&c, opt_d(A, "--eta", 0.5), (int)opt_l(A, "--s", 2), (int)opt_l(A, "--n", 16));
    double Cm = opt_d(A, "--Cmask", c.Cmask), be = opt_d(A, "--beta", c.beta), la = opt_d(A, "--lambda", c.lambda);
    tensor_report(stdout, Cm, be, la, (int)opt_l(A, "--m", 6), (int)opt_l(A, "--q", 3));
    return 0;
}

static int cmd_params(args *A)
{
    double eta = opt_d(A, "--eta", 0.5);
    chain c; chain_build(&c, eta, (int)opt_l(A, "--s", 2), (int)opt_l(A, "--n", 16));
    chain_print(stdout, &c);
    paper_sizes(stdout, eta, opt_d(A, "--epsA", 1));
    return 0;
}

static int cmd_form(args *A)
{
    const char *F = pos(A, 0); if (!F) F = "abc";
    long x = 1, y = 8;
    const char *P = opt_s(A, "--P", NULL);
    if (P && sscanf(P, "%ld:%ld", &x, &y) != 2) { fprintf(stderr, "abcp: --P x:y\n"); return 2; }
    long box = P ? 0 : opt_l(A, "--box", 200);
    return form_report(stdout, F, (int)opt_l(A, "--r", 0), x, y, opt_d(A, "--eta", 0.1), box) ? 0 : 1;
}

static int cmd_mason(args *A)
{
    const char *f = pos(A, 0), *g = pos(A, 1), *h = pos(A, 2);
    if (!f || !g) { f = "(t^3+3t)^2"; g = "3t^2+8"; h = "(t^2+2)^3"; }
    return mason_report(stdout, f, g, h) ? 0 : 1;
}

static int cmd_frey(args *A)
{
    const char *a = pos(A, 0), *b = pos(A, 1);
    if (!a || !b) { a = "2"; b = "6436341"; }
    triple t; triple_init(&t); char err[256];
    if (!triple_parse(&t, a, b, NULL, err, sizeof err)) { fprintf(stderr, "abcp: %s\n", err); return 1; }
    int ok = frey_report(stdout, &t, opt_flag(A, "-v"));
    triple_clear(&t); return ok ? 0 : 1;
}

static int cmd_belyi(args *A)
{
    const char *s0 = pos(A, 0), *s1 = pos(A, 1);
    if (!s0 || !s1) {
        int ok = belyi_report(stdout, "(1 2 3)", "(1 2 3)", 0);
        ok &= belyi_report(stdout, "(1 2 3 4 5)", "(1 2 3 4 5)", 0);
        ok &= belyi_report(stdout, "(1 2 3 4 5 6 7)", "(1 2 3 4 5 6 7)", 0);
        rh17_report(stdout, 4, -1, 0, 0);
        rh17_report(stdout, 3, -1, 2, 0);
        return ok ? 0 : 1;
    }
    return belyi_report(stdout, s0, s1, (int)opt_l(A, "--n", 0)) ? 0 : 1;
}

static int cmd_rh(args *A)
{
    rh17_report(stdout, (int)opt_l(A, "--N", 4), (int)opt_l(A, "--g", -1), (int)opt_l(A, "--D", 0), (int)opt_l(A, "--r", 0));
    return 0;
}

static int cmd_family(args *A) { family_report(stdout, (int)opt_l(A, "--j", 10)); return 0; }

static const char *status_rows[][3] = {
    { "1",     "Theorem A, explicit threshold tow6(10^15 N)", "IMPORTED [35, App. A]; size printed by `params`, small searches by `least`" },
    { "1",     "Theorem B over Q: h(P), N^(1)(F,P), defect",  "COMPUTED (`form`); the constant is not effective, so only lower bounds" },
    { "1, 17", "Theorem C: (17.1), Belyi Riemann-Hurwitz",     "COMPUTED (`belyi`, `rh`); the theorem itself is not" },
    { "1, 13", "Theorem D: exceptional j for c <= N",          "COMPUTED census (`search`); the bound exp^3(C/eta) is only printed" },
    { "1.4",   "Frey curve, Mason-Stothers, 3^(2^j) family",   "COMPUTED (`frey`, `mason`, `family`)" },
    { "2",     "Witt vectors, ring laws, jets, weights",        "COMPUTED, exhaustive checks for small p, s (`witt`)" },
    { "2",     "Theorem 2.1 (finite obstruction)",              "DESCRIBED: statement only; the certificates are shown to exist, not built" },
    { "3",     "Lemma 3.2 extraction counts, (3.1)",            "COUNTED exactly for chosen eps, s, p (`vanish`); the lemma needs s >= 2^ceil(10^6/eps)" },
    { "3",     "Lemma 3.4 zero estimate (3.3)",                 "COMPUTED recursion, in log10 (`vanish`)" },
    { "3",     "Proposition 3.1 (certificate G mod p)",         "DESCRIBED" },
    { "4",     "E-grouping, digits, a_l, b_e, h_l, probes",     "COMPUTED (`triple`); local saving (2.1) reported as holding or failing" },
    { "4",     "probe matrices, ranks, Lemma 4.2 pairing",      "COMPUTED entry by entry at tiny sizes (`triple --materialize`)" },
    { "5",     "BCH sign matrix, moments (5.1), sigma_d",       "COMPUTED exactly (`signs`)" },
    { "5",     "Lemma 5.4 Koszul freeness",                     "TESTED degree by degree via Hilbert series (`signs`)" },
    { "5",     "Lemma 5.1 map T",                               "DESCRIBED" },
    { "6",     "UT_{s+1}(W_s) normal form, packets (6.1)",      "COMPUTED (`unitri`)" },
    { "6",     "Lemma 6.3 decoding",                            "DESCRIBED" },
    { "7",     "Hermite R_t, Lemma 7.3 heights, box (7.3)",     "COMPUTED exactly (`hermite`)" },
    { "7",     "move words, U_s = 3 s^3 2^s",                   "COMPUTED and verified over Z (`hermite`)" },
    { "8",     "constants (8.1), (8.7), (8.8)",                 "COMPUTED in the paper's order (`params`)" },
    { "8",     "the two error terms (8.2)",                     "DESCRIBED" },
    { "9",     "Theorem 9.1, tensor functional H",              "IMPORTED [34, Thm A.1], [36]: not computable here" },
    { "9",     "rules: wire, shared label W(S), soft_w",        "COMPUTED (`tensor`)" },
    { "10",    "joint convexity, copying lemma",                "DESCRIBED" },
    { "10",    "Corollary 10.3 rank bound",                     "COMPUTED on small tensors (`tensor`)" },
    { "11",    "four points (11.1), (11.2), X_m, L_c",          "COMPUTED, cancellation-free (`tensor`, `params`)" },
    { "12",    "Figure 5 grouping, (12.1), (12.6)",             "COMPUTED: grouping checked, least B found (`tensor`, `params`)" },
    { "13.2",  "least multiplier search",                       "COMPUTED for c <= X (`least`)" },
    { "14-16", "number fields, proof of Theorem B",             "DESCRIBED (over Q only `form`)" },
    { "App A", "s, k, Z_bad, tow6 sizes",                       "COMPUTED as iterated exponentials (`params`)" },
};

static int cmd_status(void)
{
    printf("What abcp computes, and what it only describes\n\n");
    printf("  %-7s %-46s %s\n", "Sect.", "item", "status");
    for (size_t i = 0; i < sizeof status_rows / sizeof status_rows[0]; i++)
        printf("  %-7s %-46s %s\n", status_rows[i][0], status_rows[i][1], status_rows[i][2]);
    printf("\nIMPORTED results are theorems of the companion preprints [34] (adelic comparison for tensors),\n"
           "[35] (Vojta's conjecture, explicit threshold) and [36] (asymptotic spectrum of tensors).\n"
           "No part of abcp checks the proof; it runs its finite constructions and reports their hypotheses.\n");
    return 0;
}

static int cmd_selftest(void)
{
    int fails = 0, f;
    FILE *nul = fopen("/dev/null", "w");
    printf("abcp self-test\n");
    f = witt_selftest(stdout, 1); printf("  Witt vectors (Section 2): %s\n", f ? "FAIL" : "ok"); fails += f;
    f = 0;
    uint64_t ps[3] = { 3, 5, 2 }; int ss[3] = { 2, 3, 4 };
    for (int i = 0; i < 3; i++) f += ut_checks(nul, ps[i], ss[i], 100, 1);
    printf("  unitriangular normal form (Section 6): %s\n", f ? "FAIL" : "ok"); fails += f;
    hermite H; char err[256]; memset(&H, 0, sizeof H);
    int ok = hermite_build(&H, 3, 2, 5, err, sizeof err) && H.ok_inv && H.ok_shift && H.ok_den && H.ok_modp && H.hrow <= H.hbound;
    if (H.R) hermite_clear(&H);
    printf("  Hermite transport R_t (Section 7): %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    ok = 1; for (int m = 2; m <= 12; m++) ok &= positions_check(m, nul, 0);
    printf("  Figure 5 grouping, m = 2..12 (Section 12): %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    signmat S; signcheck sc;
    ok = signmat_build(&S, 4, 4, 1, err, sizeof err);
    if (ok) { signmat_check(&S, &sc, 0.05); ok = sc.ok2 && sc.ok4; signmat_clear(&S); }
    printf("  BCH sign matrix moments (5.1): %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    f = sigma_check(4, 7, 50);
    printf("  sigma_d translation identity (Section 5.1): %s\n", f ? "FAIL" : "ok"); fails += f != 0;
    triple t; triple_init(&t); probe_run p; probe_init(&p);
    ok = triple_parse(&t, "1", "8", NULL, err, sizeof err) && probe_build(&p, &t, 0.3, 0.5, 2, 2, 1, 0, err, sizeof err);
    if (ok) ok = probe_materialize(nul, &p, &t, 2000000) == 1;
    probe_clear(&p); triple_clear(&t);
    printf("  probe matrices for 1 + 8 = 9 (Section 4): %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    ok = mason_report(nul, "(t^3+3t)^2", "3t^2+8", "(t^2+2)^3");
    printf("  Mason-Stothers, Davenport's example: %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    triple_init(&t);
    ok = triple_parse(&t, "2", "6436341", NULL, err, sizeof err) && frey_report(nul, &t, 0);
    triple_clear(&t);
    printf("  Frey curve for 2 + 3^10 109 = 23^5: %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    ok = belyi_report(nul, "(1 2 3 4 5)", "(1 2 3 4 5)", 0);
    printf("  Riemann-Hurwitz for a 5-cycle Belyi map: %s\n", ok ? "ok" : "FAIL"); fails += !ok;
    hit h[64]; long h1; long n = abc_search(1000, 1.4, h, 64, &h1);
    ok = n >= 1 && h1 == 31;         /* 31 abc hits (rad(abc) < c) with c <= 1000 */
    printf("  abc hits with c <= 1000: %ld (expect 31): %s\n", h1, ok ? "ok" : "FAIL"); fails += !ok;
    fclose(nul);
    printf("%d failures\n", fails);
    return fails != 0;
}

static int cmd_tour(void)
{
    char *v[] = { NULL };
    args A = { 0, v };
    printf("A tour of the direct proof of Theorem D (Section 1.6), one stage per heading.\n");
    rule("1. a triple, its E-grouping and probe (Section 4)");
    { char *w[] = { "2", "6436341", "--eta", "0.1", "--eps", "0.5", "--k", "3", "--T", "4" }; args B = { 10, w }; cmd_triple(&B); }
    rule("2. Witt jets: the coordinates the certificates live in (Section 2)");
    { char *w[] = { "--p", "2", "--s", "3", "--z", "5" }; args B = { 6, w }; cmd_witt(&B); }
    rule("3. counting vanishing conditions (Lemma 3.2) and the zero estimate (Lemma 3.4)");
    { char *w[] = { "--eps", "0.009", "--s", "2", "--p", "3", "--T0", "60" }; args B = { 8, w }; cmd_vanish(&B); }
    rule("4. polarization: BCH signs and Koszul freeness (Section 5)");
    cmd_signs(&A);
    rule("5. the unitriangular group and packets (Section 6)");
    { char *w[] = { "--p", "3", "--s", "2", "--trials", "50" }; args B = { 6, w }; cmd_unitri(&B); }
    rule("6. Hermite transport and move words (Section 7)");
    cmd_hermite(&A);
    rule("7. four points, positions and the final contradiction (Sections 9-12)");
    cmd_tensor(&A);
    rule("8. the order of choices and the size of the constants (Section 8, Appendix A)");
    cmd_params(&A);
    rule("9. what Theorem D counts, among small triples (Section 13.1)");
    { char *w[] = { "100000", "--top", "8" }; args B = { 3, w }; cmd_search(&B); }
    rule("10. computed or described?");
    return cmd_status();
}

static void usage(void)
{
    printf("abcp — data types and processes of OpenAI's \"The abc conjecture\" (11 Dec 2026)\n\n"
           "  abcp triple A B [C] [--eta e] [--eps e|--paper] [--E n] [--k n] [--T n] [--J0 0|1] [--hypothetical] [--materialize] [-v]\n"
           "                       Sections 1, 4: a triple, its E-grouping (4.3), digits, h_l, probes, balance of norms\n"
           "                       numbers may be given factored: 2^5*3*7^2; --hypothetical allows A + B != C for paper-sized runs\n"
           "  abcp search [N] [--q 1.3] [--eta 0.3] [--top 15]     all abc hits with c <= N, Theorem D census\n"
           "  abcp least [X] [--u 1 --v 2]                         Section 13.2: least K for eps = u/v over c <= X\n"
           "  abcp witt [--p 2 --s 3 --z 5 --D d] | --selftest     Section 2: slots, ghosts, ring laws, jets\n"
           "  abcp vanish [--eps 0.009 --s 2 --p 3 --T0 100]       Section 3: Lemma 3.2 counts, zero estimate (3.3)\n"
           "  abcp signs [--f 4 --Q 4 --reps 1 --q 2 --D 4]        Section 5: BCH sign matrix, (5.1), Koszul freeness\n"
           "  abcp unitri [--p 3 --s 2 --q 2 --a 0.2]              Section 6: normal form N(g) h, packets (6.1)\n"
           "  abcp hermite [--m 3 --nu 2 --t 5 --s 3 --M 4 --L 10] Section 7: R_t, heights, box (7.3), move words\n"
           "  abcp tensor [--eta 0.5 --s 2 --n 16 | --Cmask --beta --lambda] [--m 6 --q 3]\n"
           "                       Sections 9-12: tensor rules, four points (11.1)-(11.2), Figure 5, Cor. 10.3\n"
           "  abcp params [--eta 0.5 --s 2 --n 16]                 Section 8, 12, Appendix A: every constant in order\n"
           "  abcp form [F|abc] [--r r] [--P x:y | --box 200] [--eta 0.1]   Theorem B over Q for F(X,Y) = Y^r f(X/Y)\n"
           "  abcp mason [f g [h]]                                 Mason-Stothers with the Wronskian proof\n"
           "  abcp frey [a b]                                      Frey-Hellegouarch curve, a_p at bad primes\n"
           "  abcp family [--j 10]                                 1 + (3^m - 1) = 3^m, m = 2^j\n"
           "  abcp belyi [s0 s1]                                   Riemann-Hurwitz for Belyi maps, (17.1)\n"
           "  abcp rh [--N 4 --g g --D 0 --r r]                    (17.1) for a projection of degree N\n"
           "  abcp status                                          what is computed, what is only described\n"
           "  abcp selftest                                        all built-in checks; nonzero exit on failure\n"
           "  abcp tour                                            one run of every stage, in proof order\n");
}

int main(int argc, char **argv)
{
    if (argc < 2 || !strcmp(argv[1], "help") || !strcmp(argv[1], "--help") || !strcmp(argv[1], "-h")) { usage(); return argc < 2 ? 2 : 0; }
    args A = { argc - 2, argv + 2 };
    const char *c = argv[1];
    if (!strcmp(c, "triple")) return cmd_triple(&A);
    if (!strcmp(c, "search")) return cmd_search(&A);
    if (!strcmp(c, "least")) return cmd_least(&A);
    if (!strcmp(c, "witt")) return cmd_witt(&A);
    if (!strcmp(c, "vanish") || !strcmp(c, "zero")) return cmd_vanish(&A);
    if (!strcmp(c, "signs") || !strcmp(c, "koszul") || !strcmp(c, "polar")) return cmd_signs(&A);
    if (!strcmp(c, "unitri") || !strcmp(c, "packets")) return cmd_unitri(&A);
    if (!strcmp(c, "hermite") || !strcmp(c, "transport")) return cmd_hermite(&A);
    if (!strcmp(c, "tensor")) return cmd_tensor(&A);
    if (!strcmp(c, "params")) return cmd_params(&A);
    if (!strcmp(c, "form")) return cmd_form(&A);
    if (!strcmp(c, "mason")) return cmd_mason(&A);
    if (!strcmp(c, "frey")) return cmd_frey(&A);
    if (!strcmp(c, "family")) return cmd_family(&A);
    if (!strcmp(c, "belyi")) return cmd_belyi(&A);
    if (!strcmp(c, "rh")) return cmd_rh(&A);
    if (!strcmp(c, "status")) return cmd_status();
    if (!strcmp(c, "selftest") || !strcmp(c, "check")) return cmd_selftest();
    if (!strcmp(c, "tour")) return cmd_tour();
    fprintf(stderr, "abcp: unknown command '%s' (try abcp help)\n", c);
    return 2;
}
