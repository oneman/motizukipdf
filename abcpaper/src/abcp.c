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
#include "status.h"
#include "saving.h"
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
            if (strcmp(f, "--hypothetical") && strcmp(f, "--materialize") && strcmp(f, "--selftest") && strcmp(f, "--verbose") && strcmp(f, "--paper") && strcmp(f, "--no-cross") && strcmp(f, "--no-records")) i++;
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



/* ---- the local saving (2.1) across parameters, triples and heights ---- */
static void json_res(FILE *j, const char *key, const sv_res *r, double H, int comma)
{
    fprintf(j, "  \"%s\": {\"E\": %d, \"k\": %ld, \"b\": %llu, \"logb\": %.10g, \"T\": %ld, \"eta\": %.10g, \"eps\": %.10g, \"zeta\": %.10g,"
               " \"U0\": %.10g, \"kstar\": %.10g, \"nempty\": %d, \"lstar\": %d,"
               " \"inf\": [%.10g, %.10g, %.10g], \"fin\": %.10g, \"total\": %.10g, \"maxinf\": %.10g, \"target\": %.10g, \"nu\": %.10g,"
               " \"ok_sum\": %d, \"ok_max\": %d, \"holds\": %d,"
               " \"heur\": %.10g, \"d_size\": %.10g, \"d_empty\": %.10g, \"d_partial\": %.10g, \"d_norm\": %.10g, \"d_rinf\": %.10g,"
               " \"d_group\": %.10g, \"d_efin\": %.10g, \"d_rfin\": %.10g, \"H\": %.10g}%s\n",
            key, r->E, r->k, (unsigned long long)r->b, r->logb, r->T, r->eta, r->eps, r->zeta, r->U0, r->kstar, r->nempty, r->lstar,
            r->inf[0], r->inf[1], r->inf[2], r->fin, r->total, r->maxinf, r->target, r->nu, r->ok_sum, r->ok_max, r->holds,
            r->heur, r->d_size, r->d_empty, r->d_partial, r->d_norm, r->d_rinf, r->d_group, r->d_efin, r->d_rfin, H, comma ? "," : "");
}
static const char *hfmt(double H)
{
    static char b[4][48]; static int k; char *s = b[k++ & 3];
    if (isnan(H)) snprintf(s, 48, "-");
    else if (!isfinite(H)) snprintf(s, 48, "beyond the scan");
    else if (H < 1e5) snprintf(s, 48, "%.1f", H);
    else snprintf(s, 48, "%.3e", H);
    return s;
}
static const char *cfmt(double H)      /* c = e^H as a decimal size */
{
    static char b[4][48]; static int k; char *s = b[k++ & 3];
    if (!isfinite(H)) snprintf(s, 48, "-");
    else { double d = H / log(10.0); if (d < 15) snprintf(s, 48, "c ~ %.3g", exp(H)); else snprintf(s, 48, "c ~ 10^%.4g", d); }
    return s;
}
static double eta_for(const shape *s, double eta)   /* the triple must be exceptional at eta: use min(eta, 1 - R/H) */
{
    double em = shape_eta_max(s) * (1 - 1e-12);
    return eta < em ? eta : em;
}

static int cmd_saving(args *A)
{
    const char *a = pos(A, 0), *b = pos(A, 1), *c = pos(A, 2);
    if (!a || !b) {
        fprintf(stderr, "usage: abcp saving A B [C] [--eta 0.3] [--Emax 40] [--E n --k n | --E n --b n] [--T n] [--hypothetical] [--json FILE]\n"
                        "       the local saving (2.1) of Section 4.3 at one triple: the exact sum and what it is made of, the best\n"
                        "       free choice of E and base b, the paper's recipe, the margin as E, b, T and eta move, and the height\n"
                        "       at which the same shape, scaled up, satisfies (2.1)\n");
        return 2;
    }
    triple t; triple_init(&t); t.nonsum = opt_flag(A, "--hypothetical");
    char err[256];
    if (!triple_parse(&t, a, b, c, err, sizeof err)) { fprintf(stderr, "abcp: %s\n", err); triple_clear(&t); return 1; }
    triple_print(stdout, &t);
    shape s; shape_from_triple(&t, &s);
    double eta0 = opt_d(A, "--eta", 0.3), em = shape_eta_max(&s);
    if (em <= 0) { printf("this triple is not exceptional at any eta > 0; (2.1) is never asked of it\n"); triple_clear(&t); return 0; }
    double eta = eta_for(&s, eta0);
    int Emax = (int)opt_l(A, "--Emax", 40);
    long Tfix = opt_l(A, "--T", 0);
    const char *jf = opt_s(A, "--json", NULL);
    double H = s.H;
    if (eta < eta0) printf("  eta = %g is more than this triple allows; using eta = %.6f (= 1 - R/H)\n", eta0, eta);

    rule("what (2.1) asks, and the exact sum at J0 = 0");
    printf("  Theorem 2.1 (ii) asks of the three probes S_a, S_b, S_c of (4.6), for every large multiple T of T0:\n"
           "     log max_l ||S_l||_inf <= 3 T H     and     sum over all places v of min_l log ||S_l||_v <= -zeta T H,  zeta = eta/4.\n"
           "  With J0 = floor(rho T) = 0 (rho = eps/(400 s), so J0 = 0 for every T below 400 s/eps) a probe has one column,\n"
           "  entries h_l(z) z^I with |I| <= L_l, and both sides are exact:\n"
           "     log||S_l||_inf = log h_l(z) + L_l log b,    sum over finite v of min_l log||S_l||_v = -(log h_a(z) + log h_b(z) + log h_c(z)).\n"
           "  J0 = 0 and T -> infinity are the most favourable choices, so a failure below is a failure for every T and J0.\n"
           "  H = %.6f, R = %.6f, eta = %.6f, so the sum must be <= %.6f per unit T (%.4f H).\n", H, s.R, eta, -eta / 4 * H, -eta / 4);

    /* the paper's recipe */
    rule("1. the paper's recipe at this triple (Section 4.1)");
    sv_res rec; double kpaper = 0, H42 = sv_recipe_height(eta, &kpaper);
    int hasrec = 3 / (eta / 1000) <= 200000 && sv_recipe(&s, eta, Tfix, &rec);
    if (hasrec) {
        printf("  eps = eta/1000 = %.6g, E = ceil(3/eps) = %d, U0 = E(E+1)/2 = %.6g, k >= (U0+2)/eps = %.6g, so b = %s\n",
               rec.eps, rec.E, rec.U0, kpaper, rec.b ? "2" : "ceil(e^(H/k))");
        printf("  (4.2) needs H >= %.4e before the paper's estimates apply; this triple has H = %.4f\n", H42, H);
        sv_print_decomp(stdout, &rec, H);
        printf("  -> %s: the %d empty factors cost %.4g H; the saving is %.4g H.\n", rec.holds ? "(2.1) HOLDS" : "(2.1) FAILS",
               rec.nempty, rec.d_empty / H, rec.fin / H);
    } else printf("  E = ceil(3000/eta) is too large to lay out at eta = %g\n", eta);

    /* the best free choice */
    rule("2. the best free choice of E and base b (T -> infinity)");
    sv_res best; long tried = sv_best(&s, eta, eta / 1000, Emax, Tfix, &best);
    printf("  searched E = 2..%d and every base b_k = ceil(c^(1/k)) down to b = 2: %ld parameter sets\n", Emax, tried);
    printf("  best: "); sv_print_line(stdout, &best, H); printf("\n");
    sv_print_decomp(stdout, &best, H);
    if (s.exact && best.k > 0 && best.k < 2000000000L) {
        /* the same parameters through the bignum probe construction of `abcp triple` */
        probe_run p; probe_init(&p); int Tc = Tfix > 0 && Tfix < 1000000 ? (int)Tfix : 1000;
        sv_par P = { eta, eta / 1000, best.E, best.k, 0, Tc }; sv_res chk; sv_eval(&s, &P, &chk);
        if (probe_build(&p, &t, eta, eta / 1000, best.E, best.k, Tc, 0, err, sizeof err))
            printf("  check: at T = %d the bignum probes of `abcp triple` give sum/T = %.10f, this formula %.10f: %s\n", Tc, p.total_lo / Tc, chk.total,
                   fabs(p.total_lo / Tc - chk.total) <= 1e-8 * (1 + fabs(chk.total)) ? "agree" : "DISAGREE");
        probe_clear(&p);
    }

    /* margin as the parameters move */
    rule("3. the margin as the parameters move (margin = sum/T + zeta H, needs <= 0)");
    printf("  (a) the base b at E = %d\n      %6s %22s %12s %10s %10s %8s\n", best.E, "k", "b", "sum/T", "sum/(TH)", "margin/H", "");
    if (s.exact) {
        u128 prev = 0; int rows = 0;
        for (long k = 1; rows < 60; k++) {
            sv_par P = { eta, eta / 1000, best.E, k, 0, Tfix }; sv_res r;
            if (!sv_eval(&s, &P, &r)) break;
            if ((u128)r.b == prev && r.b != 2) continue;
            prev = r.b; rows++;
            printf("      %6ld %22llu %12.4f %10.4f %10.4f %8s\n", k, (unsigned long long)r.b, r.total, r.nu, r.nu + r.zeta, r.holds ? "holds" : "fails");
            if (r.b == 2) break;
        }
    }
    printf("  (b) E, each with its best base\n      %4s %22s %8s %12s %10s %10s %8s\n", "E", "b", "empty", "sum/T", "sum/(TH)", "margin/H", "");
    for (int E = 2; E <= Emax; E++) {
        sv_res bestE; memset(&bestE, 0, sizeof bestE); int have = 0;
        if (s.exact) {
            u128 prev = 0;
            for (long k = 1; ; k++) {
                sv_par P = { eta, eta / 1000, E, k, 0, Tfix }; sv_res r;
                if (!sv_eval(&s, &P, &r)) break;
                if ((u128)r.b != prev && (!have || r.ok_max > bestE.ok_max || (r.ok_max == bestE.ok_max && r.total < bestE.total))) { bestE = r; have = 1; }
                if (r.b == 2) break;
                prev = r.b;
            }
        }
        if (!have) continue;
        if (E <= 12 || E % 5 == 0 || E == best.E)
            printf("      %4d %22llu %8d %12.4f %10.4f %10.4f %8s\n", E, (unsigned long long)bestE.b, bestE.nempty, bestE.total, bestE.nu, bestE.nu + bestE.zeta, bestE.holds ? "holds" : "fails");
    }
    printf("  (c) T at the best E and b (T only enters through floor(T x_e) and ceil(mu T))\n      %8s %12s %10s\n", "T", "sum/T", "sum/(TH)");
    long Ts[] = { 1, 2, 3, 5, 10, 30, 100, 1000, 100000, 0 };
    for (int i = 0; i < 10; i++) {
        sv_par P = { eta, eta / 1000, best.E, best.k, best.k ? 0 : best.b, Ts[i] }; sv_res r; sv_eval(&s, &P, &r);
        char ts[24]; if (Ts[i]) snprintf(ts, sizeof ts, "%ld", Ts[i]); else snprintf(ts, sizeof ts, "limit");
        printf("      %8s %12.4f %10.4f\n", ts, r.total, r.nu);
    }
    printf("  (d) eta: the target -zeta H = -eta H/4 against the best sum %.4f H\n      %8s %10s %8s\n", best.nu, "eta", "-eta/4", "");
    for (double e = 0.05; e < em + 0.05; e += 0.05) {
        double ee = e < em ? e : em;
        printf("      %8.4f %10.4f %8s\n", ee, -ee / 4, best.nu <= -ee / 4 ? "holds" : "fails");
        if (ee >= em) break;
    }

    /* crossover */
    rule("4. where it starts to hold: the same shape scaled up");
    printf("  Multiply every log p by lambda (sizes only, like `triple --hypothetical`): H, R, the quality and the exponent pattern\n"
           "  scale or stay as they are, and the question is the least height at which (2.1) holds.\n");
    sv_cross x; sv_crossover(&s, eta, Emax, opt_d(A, "--lammax", 1e12), &x);
    printf("      %16s %14s %14s %14s %10s\n", "lambda", "H", "best sum/TH", "recipe sum/TH", "-zeta");
    double grid[] = { 1, 2, 3, 5, 10, 20, 50, 100, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10 };
    for (int i = 0; i < 16; i++) {
        shape sc; shape_scale(&s, grid[i], &sc); sv_res rb, rr;
        sv_best(&sc, eta, eta / 1000, Emax, 0, &rb);
        int okr = hasrec && sv_recipe(&sc, eta, 0, &rr);
        char rs[32]; if (okr) snprintf(rs, sizeof rs, "%.5f", rr.nu); else snprintf(rs, sizeof rs, "-");
        printf("      %16.4g %14s %14.5f %14s %10.4f\n", grid[i], hfmt(sc.H), rb.nu, rs, -eta / 4);
    }
    printf("\n  the height ladder for this shape at eta = %.4f:\n", eta);
    printf("    this triple                                   H = %-16s %s\n", hfmt(H), cfmt(H));
    printf("    best free E, b: sum < 0 (some zeta > 0)       H = %-16s %s\n", hfmt(x.H_neg), cfmt(x.H_neg));
    printf("    best free E, b: (2.1) with zeta = eta/4       H = %-16s %s", hfmt(x.H_free), cfmt(x.H_free));
    if (isfinite(x.H_free)) printf("   (E = %d, b = %llu)", x.at_free.E, (unsigned long long)x.at_free.b);
    printf("\n    the paper's recipe (E = ceil(3000/eta))       H = %-16s %s\n", hfmt(x.H_recipe), cfmt(x.H_recipe));
    printf("    the paper's sufficient condition (4.2)        H = %-16s %s\n", hfmt(x.H_42), cfmt(x.H_42));
    printf("    Theorem 2.1's H_min                           far larger still (Section 8, Appendix A: `abcp params`)\n");

    if (jf) {
        FILE *j = fopen(jf, "w");
        if (!j) { fprintf(stderr, "abcp: cannot write %s\n", jf); triple_clear(&t); return 1; }
        fprintf(j, "{\n  \"name\": \"%s\", \"H\": %.10g, \"R\": %.10g, \"q\": %.10g, \"eta\": %.10g, \"eta_max\": %.10g, \"logA\": [%.10g, %.10g, %.10g],\n",
                s.name, H, s.R, s.q, eta, em, s.logA[0], s.logA[1], s.logA[2]);
        if (hasrec) json_res(j, "recipe", &rec, H, 1);
        json_res(j, "best", &best, H, 1);
        /* heat map over (E, k) */
        fprintf(j, "  \"grid\": [");
        int first = 1;
        if (s.exact) for (int E = 2; E <= Emax; E++) {
            u128 prev = 0;
            for (long k = 1; ; k++) {
                sv_par P = { eta, eta / 1000, E, k, 0, 0 }; sv_res r;
                if (!sv_eval(&s, &P, &r)) break;
                if ((u128)r.b != prev) {
                    fprintf(j, "%s\n    {\"E\": %d, \"k\": %ld, \"b\": %llu, \"nu\": %.8g, \"ok_max\": %d, \"holds\": %d, \"nempty\": %d, \"empty\": %.8g}",
                            first ? "" : ",", E, k, (unsigned long long)r.b, r.nu, r.ok_max, r.holds, r.nempty, r.d_empty / H);
                    first = 0;
                }
                if (r.b == 2) break;
                prev = r.b;
            }
        }
        fprintf(j, "\n  ],\n  \"T\": [");
        for (int i = 0; i < 10; i++) { sv_par P = { eta, eta / 1000, best.E, best.k, best.k ? 0 : best.b, Ts[i] }; sv_res r; sv_eval(&s, &P, &r); fprintf(j, "%s{\"T\": %ld, \"nu\": %.10g}", i ? ", " : "", Ts[i], r.nu); }
        fprintf(j, "],\n  \"curve\": [");
        for (int i = 0; i <= 8 * 14; i++) {
            double lam = pow(10, i / 8.0); shape sc; shape_scale(&s, lam, &sc); sv_res rb, rr;
            sv_best(&sc, eta, eta / 1000, Emax, 0, &rb);
            int okr = hasrec && sv_recipe(&sc, eta, 0, &rr);
            char rs[32]; if (okr) snprintf(rs, sizeof rs, "%.8g", rr.nu); else snprintf(rs, sizeof rs, "null");
            fprintf(j, "%s\n    {\"lambda\": %.8g, \"H\": %.8g, \"best\": %.8g, \"bestE\": %d, \"bestb\": %llu, \"best_empty\": %.8g, \"best_holds\": %d, \"recipe\": %s}",
                    i ? "," : "", lam, sc.H, rb.nu, rb.E, (unsigned long long)rb.b, rb.d_empty / sc.H, rb.holds, rs);
        }
        fprintf(j, "\n  ],\n  \"cross\": {\"H_free\": %.10g, \"H_neg\": %.10g, \"H_recipe\": %.10g, \"H_42\": %.10g, \"free_E\": %d, \"free_b\": %llu}\n}\n",
                isfinite(x.H_free) ? x.H_free : -1, isfinite(x.H_neg) ? x.H_neg : -1, isfinite(x.H_recipe) ? x.H_recipe : -1, x.H_42,
                x.at_free.E, (unsigned long long)x.at_free.b);
        fclose(j);
        printf("\n  wrote %s\n", jf);
    }
    triple_clear(&t);
    return 0;
}

/* s cut to w display columns (UTF-8 aware, "..." when cut) and padded with spaces */
static void utf8_fit(char *out, int len, const char *s, int w)
{
    int cols = 0, o = 0; const unsigned char *p = (const unsigned char *)s;
    int total = 0; for (const unsigned char *q = p; *q; q++) total += (*q & 0xC0) != 0x80;
    int keep = total <= w ? total : w - 3;
    while (*p && cols < keep && o < len - 8) {
        out[o++] = (char)*p++; while ((*p & 0xC0) == 0x80 && o < len - 8) out[o++] = (char)*p++;
        cols++;
    }
    if (total > w) { for (int i = 0; i < 3; i++) out[o++] = '.'; cols += 3; }
    while (cols < w && o < len - 1) { out[o++] = ' '; cols++; }
    out[o] = 0;
}

typedef struct { shape s; double eta; int hasrec, record; sv_res rec, best, rec42; sv_cross x; uint64_t a, c; } sweep_row;
static int row_cmp(const void *p, const void *q) { const sweep_row *x = p, *y = q; return x->s.q < y->s.q ? 1 : x->s.q > y->s.q ? -1 : 0; }
static int dbl_cmp(const void *p, const void *q) { double x = *(const double *)p, y = *(const double *)q; return x < y ? -1 : x > y; }

static int cmd_sweep(args *A)
{
    uint64_t N = (uint64_t)opt_d(A, "--N", pos(A, 0) ? atof(pos(A, 0)) : 1000000);
    double qmin = opt_d(A, "--q", 1.2), eta0 = opt_d(A, "--eta", 0.3);
    int Emax = (int)opt_l(A, "--Emax", 40), cross = !opt_flag(A, "--no-cross"), records = !opt_flag(A, "--no-records");
    long top = opt_l(A, "--top", 40);
    const char *csv = opt_s(A, "--csv", NULL), *jf = opt_s(A, "--json", NULL);
    long cap = 200000;
    hit *h = malloc(sizeof(hit) * (size_t)cap);
    long h1 = 0, n = N >= 2 ? abc_search(N, qmin, h, cap, &h1) : 0;
    if (n < 0) { fprintf(stderr, "abcp: N must be in 2..20000000\n"); free(h); return 1; }
    if (n > cap) n = cap;
    sweep_row *R = calloc((size_t)(n + sv_nrecords), sizeof(sweep_row));
    long m = 0; char err[256];
    if (records) for (int i = 0; i < sv_nrecords; i++) {
        triple t; triple_init(&t);
        if (!triple_parse(&t, sv_records[i][0], sv_records[i][1], sv_records[i][2], err, sizeof err)) { fprintf(stderr, "abcp: record %d: %s\n", i + 1, err); triple_clear(&t); continue; }
        shape_from_triple(&t, &R[m].s); R[m].record = 1;
        R[m].a = bn_fits_i64(&t.x[0].v) ? (uint64_t)bn_get_i64(&t.x[0].v) : 0;
        R[m].c = bn_fits_i64(&t.x[2].v) ? (uint64_t)bn_get_i64(&t.x[2].v) : 0;
        m++; triple_clear(&t);
    }
    for (long i = 0; i < n; i++) {
        int dup = 0; for (long k = 0; k < m; k++) if (R[k].a == h[i].a && R[k].c == h[i].c) dup = 1;
        if (dup) continue;
        triple t; triple_init(&t);
        if (triple_set_u64(&t, h[i].a, h[i].b, err, sizeof err)) { shape_from_triple(&t, &R[m].s); R[m].a = h[i].a; R[m].c = h[i].c; m++; }
        triple_clear(&t);
    }
    free(h);
    qsort(R, (size_t)m, sizeof *R, row_cmp);
    printf("The local saving (2.1) at %ld real triples: %severy abc hit with c <= %llu and quality >= %g.\n",
           m, records ? "the 13 record triples of quality > 1.5 and " : "", (unsigned long long)N, qmin);
    printf("Each triple is tested at eta = min(%g, 1 - R/H), so it is exceptional at the eta it is tested at; zeta = eta/4.\n"
           "recipe: the paper's eps = eta/1000, E = ceil(3/eps), k = ceil((U0+2)/eps) (so b = 2), J0 = 0, T -> infinity.\n"
           "best:   the most favourable E in 2..%d and base b_k = ceil(c^(1/k)), J0 = 0, T -> infinity.\n"
           "Both columns are sum/(T H); (2.1) needs <= -zeta and the bound 3H at infinity.%s\n\n",
           eta0, Emax, cross ? "  H*: least height at which the same shape, scaled, satisfies (2.1) with the best choice; H*rec: with the recipe." : "");
    double H42 = sv_recipe_height(eta0, NULL);
    long nrec_hold = 0, nfree_hold = 0, nneg = 0, nrec = 0;
    double *hs = malloc(sizeof(double) * (size_t)(m + 1)), *hr = malloc(sizeof(double) * (size_t)(m + 1)); long nhs = 0, nhr = 0;
    for (long i = 0; i < m; i++) {
        sweep_row *w = &R[i];
        w->eta = eta_for(&w->s, eta0);
        w->hasrec = 3 / (w->eta / 1000) <= 200000 && sv_recipe(&w->s, w->eta, 0, &w->rec);
        sv_best(&w->s, w->eta, w->eta / 1000, Emax, 0, &w->best);
        if (w->hasrec) {
            nrec++; nrec_hold += w->rec.holds;
            shape s42; shape_scale(&w->s, sv_recipe_height(w->eta, NULL) / w->s.H, &s42);   /* the same shape at the height (4.2) asks for */
            sv_recipe(&s42, w->eta, 0, &w->rec42);
        }
        nfree_hold += w->best.holds;
        nneg += w->best.ok_max && w->best.total < 0;
        if (cross) {
            sv_crossover(&w->s, w->eta, Emax, 1e12, &w->x);
            if (isfinite(w->x.H_free)) hs[nhs++] = w->x.H_free;
            if (isfinite(w->x.H_recipe)) hr[nhr++] = w->x.H_recipe;   /* NaN when eta is too small to scan */
        }
    }
    printf("  %-44s %7s %6s %6s %12s %16s %8s %7s", "triple", "H", "q", "eta", "recipe", "best (E, b)", "-zeta", "(2.1)");
    if (cross) printf(" %10s %11s", "H*", "H*rec");
    printf("\n");
    for (long i = 0; i < m && i < top; i++) {
        sweep_row *w = &R[i];
        char nm[200]; utf8_fit(nm, sizeof nm, w->s.name, 44);
        char rs[24]; if (w->hasrec) snprintf(rs, sizeof rs, "%.4g", w->rec.nu); else snprintf(rs, sizeof rs, "-");
        char bs[32]; snprintf(bs, sizeof bs, "%+.4f (%d, %llu)", w->best.nu, w->best.E, (unsigned long long)w->best.b);
        printf("  %s %7.2f %6.4f %6.4f %12s %16s %8.4f %7s", nm, w->s.H, w->s.q, w->eta, rs, bs, -w->best.zeta, w->best.holds ? "holds" : "fails");
        if (cross) printf(" %10s %11s", hfmt(w->x.H_free), hfmt(w->x.H_recipe));
        printf("\n");
    }
    if (m > top) printf("  ... %ld more (--top n shows more, --csv FILE writes all)\n", m - top);
    double bestnu = INFINITY; long bi = -1;
    for (long i = 0; i < m; i++) if (R[i].best.ok_max && R[i].best.nu < bestnu) { bestnu = R[i].best.nu; bi = i; }
    double maxH = 0, minrec = INFINITY;
    for (long i = 0; i < m; i++) { if (R[i].s.H > maxH) maxH = R[i].s.H; if (R[i].hasrec && R[i].rec.nu < minrec) minrec = R[i].rec.nu; }
    printf("\nsummary over %ld triples (largest H = %.2f):\n", m, maxH);
    printf("  the paper's recipe satisfies (2.1) at %ld of %ld; its sum is at least %.4g H: each of the thousands of factors G_le = 1\n"
           "    of E = ceil(3000/eta) still takes a whole binary digit\n", nrec_hold, nrec, minrec);
    printf("  the best free choice satisfies (2.1) at %ld of %ld; its sum is negative (some smaller zeta would do) at %ld\n", nfree_hold, m, nneg);
    if (bi >= 0) printf("  the smallest best sum: %+.4f H at %s (E = %d, b = %llu), needed %.4f H\n", bestnu, R[bi].s.name, R[bi].best.E, (unsigned long long)R[bi].best.b, -R[bi].best.zeta);
    if (cross && nhs) {
        qsort(hs, (size_t)nhs, sizeof(double), dbl_cmp); qsort(hr, (size_t)nhr, sizeof(double), dbl_cmp);
        printf("  scaled up, the best choice starts to satisfy (2.1) at H* between %.1f and %.1f (median %.1f): c between 10^%.0f and 10^%.0f\n",
               hs[0], hs[nhs - 1], hs[nhs / 2], hs[0] / log(10.0), hs[nhs - 1] / log(10.0));
        if (nhr) printf("  the paper's recipe starts at H*rec between %.3e and %.3e (median %.3e)\n", hr[0], hr[nhr - 1], hr[nhr / 2]);
        printf("  the paper's own sufficient height (4.2) at eta = %g: H >= %.3e\n", eta0, H42);
        long n42 = 0, h42 = 0; for (long i = 0; i < m; i++) if (R[i].hasrec) { n42++; h42 += R[i].rec42.holds; }
        printf("  every shape scaled to its height (4.2): the recipe satisfies (2.1) at %ld of %ld\n", h42, n42);
    }
    if (csv) {
        FILE *f = fopen(csv, "w");
        if (!f) { fprintf(stderr, "abcp: cannot write %s\n", csv); }
        else {
            fprintf(f, "triple,H,R,q,eta,recipe_nu,recipe_holds,best_nu,best_E,best_b,best_nempty,best_empty_H,best_holds,best_ok_max,target,H_free,H_neg,H_recipe\n");
            for (long i = 0; i < m; i++) {
                sweep_row *w = &R[i];
                fprintf(f, "\"%s\",%.8g,%.8g,%.8g,%.8g,", w->s.name, w->s.H, w->s.R, w->s.q, w->eta);
                if (w->hasrec) fprintf(f, "%.8g,%d,", w->rec.nu, w->rec.holds); else fprintf(f, ",,");
                fprintf(f, "%.8g,%d,%llu,%d,%.8g,%d,%d,%.8g,", w->best.nu, w->best.E, (unsigned long long)w->best.b, w->best.nempty, w->best.d_empty / w->s.H, w->best.holds, w->best.ok_max, -w->best.zeta);
                if (cross) fprintf(f, "%.8g,%.8g,%.8g\n", isfinite(w->x.H_free) ? w->x.H_free : -1, isfinite(w->x.H_neg) ? w->x.H_neg : -1, isfinite(w->x.H_recipe) ? w->x.H_recipe : -1);
                else fprintf(f, ",,\n");
            }
            fclose(f); printf("  wrote %s\n", csv);
        }
    }
    if (jf) {
        FILE *f = fopen(jf, "w");
        if (f) {
            fprintf(f, "{\"N\": %llu, \"qmin\": %g, \"eta\": %g, \"Emax\": %d, \"H42\": %.10g, \"rows\": [", (unsigned long long)N, qmin, eta0, Emax, H42);
            for (long i = 0; i < m; i++) {
                sweep_row *w = &R[i];
                char rs[32]; if (w->hasrec) snprintf(rs, sizeof rs, "%.8g", w->rec.nu); else snprintf(rs, sizeof rs, "null");
                fprintf(f, "%s\n {\"name\": \"%s\", \"record\": %d, \"H\": %.8g, \"R\": %.8g, \"q\": %.8g, \"eta\": %.8g, \"recipe\": %s, \"best\": %.8g, \"E\": %d, \"b\": %llu, \"empty\": %.8g, \"partial\": %.8g, \"group\": %.8g, \"norm\": %.8g, \"heur\": %.8g, \"holds\": %d, \"ok_max\": %d, \"target\": %.8g",
                        i ? "," : "", w->s.name, w->record, w->s.H, w->s.R, w->s.q, w->eta,
                        rs, w->best.nu, w->best.E, (unsigned long long)w->best.b,
                        w->best.d_empty / w->s.H, w->best.d_partial / w->s.H, w->best.d_group / w->s.H, w->best.d_norm / w->s.H, w->best.heur / w->s.H,
                        w->best.holds, w->best.ok_max, -w->best.zeta);
                if (w->hasrec) fprintf(f, ", \"H_42\": %.8g, \"recipe_at_42\": %.8g, \"recipe_at_42_holds\": %d", sv_recipe_height(w->eta, NULL), w->rec42.nu, w->rec42.holds);
                if (cross) fprintf(f, ", \"H_free\": %.8g, \"H_neg\": %.8g, \"H_recipe\": %.8g, \"free_E\": %d", isfinite(w->x.H_free) ? w->x.H_free : -1, isfinite(w->x.H_neg) ? w->x.H_neg : -1, isfinite(w->x.H_recipe) ? w->x.H_recipe : -1, w->x.at_free.E);
                fprintf(f, "}");
            }
            fprintf(f, "\n]}\n"); fclose(f); printf("  wrote %s\n", jf);
        }
    }
    free(hs); free(hr); free(R);
    return 0;
}

static int cmd_status(void)
{
    printf("What abcp computes, and what it only describes\n\n");
    printf("  %-7s %-46s %s\n", "Sect.", "item", "status");
    for (int i = 0; i < abcp_nstatus; i++)
        printf("  %-7s %-46s %s\n", abcp_status[i][0], abcp_status[i][1], abcp_status[i][2]);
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
    /* the fast formula for (2.1) against the bignum probes of `abcp triple`, and its decomposition */
    {
        const char *tr[4][3] = { { "2", "6436341", "" }, { "1", "4374", "" }, { "7^3", "3^10", "2^11*29" }, { "5^3", "2^9*3^17*13^2", "11^5*17*31^3*137" } };
        int Es[4] = { 2, 3, 5, 11 }; long ks[3] = { 2, 5, 9 }; int Tt[3] = { 1, 7, 40 };
        int bad = 0, n = 0;
        for (int i = 0; i < 4; i++) {
            triple_init(&t);
            if (!triple_parse(&t, tr[i][0], tr[i][1], tr[i][2][0] ? tr[i][2] : NULL, err, sizeof err)) { bad++; triple_clear(&t); continue; }
            shape sh; shape_from_triple(&t, &sh);
            for (int a = 0; a < 4; a++) for (int b = 0; b < 3; b++) for (int c = 0; c < 3; c++) {
                probe_init(&p); sv_res r; sv_par P = { 0.3, 0.01, Es[a], ks[b], 0, Tt[c] };
                if (!probe_build(&p, &t, 0.3, 0.01, Es[a], ks[b], Tt[c], 0, err, sizeof err) || !sv_eval(&sh, &P, &r)) { bad++; probe_clear(&p); continue; }
                double x = p.total_lo / Tt[c];
                double sum = r.heur + r.d_size + r.d_empty + r.d_partial + r.d_norm + r.d_rinf + r.d_group + r.d_efin + r.d_rfin;
                double gl = 0; for (int l = 0; l < 3; l++) for (int g = 0; g < sh.ng[l]; g++) gl += ((sh.m[l][g] + Es[a] - 1) / Es[a] - 1) * sh.lp[l][g] / 2;
                if (fabs(x - r.total) > 1e-8 * (1 + fabs(x)) || fabs(sum - r.total) > 1e-8 * (1 + fabs(x)) || fabs(gl - r.d_group) > 1e-9 * (1 + gl)) bad++;
                n++; probe_clear(&p);
            }
            triple_clear(&t);
        }
        printf("  local saving (2.1): fast formula = bignum probes, %d parameter sets; decomposition adds up: %s\n", n, bad ? "FAIL" : "ok"); fails += bad != 0;
    }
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
           "  abcp saving A B [C] [--eta 0.3 --Emax 40] [--E n --k n] [--T n] [--json FILE]\n"
           "                       Section 4.3 at one triple: the exact sum in (2.1) and what it is made of, the best\n"
           "                       free E and base b, the paper's recipe, the margin as E, b, T, eta move, the crossover height\n"
           "  abcp sweep [N] [--q 1.2 --eta 0.3 --Emax 40] [--no-records] [--no-cross] [--top 40] [--csv F] [--json F]\n"
           "                       (2.1) at the 13 record triples and every abc hit with c <= N (default 10^6)\n"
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
    if (!strcmp(c, "saving") || !strcmp(c, "margin")) return cmd_saving(&A);
    if (!strcmp(c, "sweep")) return cmd_sweep(&A);
    if (!strcmp(c, "status")) return cmd_status();
    if (!strcmp(c, "selftest") || !strcmp(c, "check")) return cmd_selftest();
    if (!strcmp(c, "tour")) return cmd_tour();
    fprintf(stderr, "abcp: unknown command '%s' (try abcp help)\n", c);
    return 2;
}
