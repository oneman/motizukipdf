/* saving.c — see saving.h */
#include "saving.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* rank 1-13 of the table "Triples by quality" (B. de Smit, Leiden), as listed on Wikipedia's
 * abc conjecture page; every one is checked (a + b = c, coprime) when it is parsed */
const char *const sv_records[][3] = {
    { "2", "3^10*109", "23^5" },
    { "11^2", "3^2*5^6*7^3", "2^21*23" },
    { "19*1307", "7*29^2*31^8", "2^8*3^22*5^4" },
    { "283", "5^11*13^2", "2^8*3^8*17^3" },
    { "1", "2*3^7", "5^4*7" },
    { "7^3", "3^10", "2^11*29" },
    { "7^2*41^2*311^3", "11^16*13^2*79", "2*3^3*5^23*953" },
    { "5^3", "2^9*3^17*13^2", "11^5*17*31^3*137" },
    { "13*19^6", "2^30*5", "3^13*11^2*31" },
    { "3^18*23*2269", "17^3*29*31^8", "2^10*5^2*7^15" },
    { "13^10*37^2", "3^7*19^5*71^4*223", "2^26*5^12*1873" },
    { "2^7*23^8", "19^9*857^2", "3^22*13*47^2*263" },
    { "239", "5^8*17^3", "2^10*37^4" },
};
const int sv_nrecords = (int)(sizeof sv_records / sizeof sv_records[0]);

/* ---------------- shapes ---------------- */
void shape_from_triple(const triple *t, shape *s)
{
    memset(s, 0, sizeof *s);
    s->lambda = 1;
    for (int l = 0; l < 3; l++) {
        const factors *f = &t->x[l].f;
        s->ng[l] = f->n;
        for (int i = 0; i < f->n && i < SV_MAXG; i++) {
            s->p[l][i] = f->p[i]; s->m[l][i] = f->e[i]; s->cnt[l][i] = 1; s->lp[l][i] = log((double)f->p[i]);
            s->logA[l] += f->e[i] * s->lp[l][i];
            s->R += s->lp[l][i];
        }
    }
    s->H = s->logA[2];
    s->q = s->R > 0 ? s->H / s->R : INFINITY;
    s->exact = t->x[0].hasv && t->x[1].hasv && t->x[2].hasv && bn_bits(&t->x[2].v) <= 126;
    if (s->exact) {
        const bn *c = &t->x[2].v; u128 v = 0;
        for (int i = c->n - 1; i >= 0; i--) v = (v << 32) | c->d[i];
        s->cval = v;
    }
    char a[3][300];
    for (int l = 0; l < 3; l++) {
        if (t->x[l].hasv && t->x[l].f.n <= 1 && (t->x[l].f.n == 0 || t->x[l].f.e[0] == 1)) bn_sprint(a[l], sizeof a[l], &t->x[l].v, 30);
        else sprint_factors(a[l], sizeof a[l], &t->x[l].f);
        if (!a[l][0]) snprintf(a[l], sizeof a[l], "1");
    }
    snprintf(s->name, sizeof s->name, "%s + %s %s %s", a[0], a[1], t->nonsum ? "~" : "=", a[2]);
}

void shape_scale(const shape *in, double lambda, shape *out)
{
    if (out != in) *out = *in;
    for (int l = 0; l < 3; l++) { for (int g = 0; g < out->ng[l]; g++) out->lp[l][g] = in->lp[l][g] * lambda; out->logA[l] = in->logA[l] * lambda; }
    out->H = in->H * lambda; out->R = in->R * lambda;
    out->lambda = in->lambda * lambda;
    if (lambda != 1) out->exact = 0;
}

double shape_eta_max(const shape *s) { return s->H > 0 ? 1 - s->R / s->H : 0; }

void shape_sprint(char *buf, int len, const shape *s)
{
    if (s->lambda == 1) snprintf(buf, len, "%s", s->name);
    else snprintf(buf, len, "(%s) scaled by %.4g", s->name, s->lambda);
}

/* ---------------- exact integers ---------------- */
static u128 pow_sat(u128 b, long k, u128 cap)          /* b^k, or cap + 1 once it exceeds cap */
{
    u128 r = 1;
    for (long i = 0; i < k; i++) { if (b && r > cap / b) return cap + 1; r *= b; }
    return r;
}
static u128 root_ceil(u128 c, long k)                   /* least r with r^k >= c */
{
    if (c <= 1) return c;
    if (k >= 127) return 2;                              /* 1 < c^(1/k) < 2 since c < 2^126 */
    long double g = powl((long double)c, 1.0L / (long double)k);
    u128 r = g < 1 ? 1 : (u128)floorl(g);
    while (r > 1 && pow_sat(r, k, c) > c) r--;
    while (pow_sat(r + 1, k, c) <= c) r++;
    return pow_sat(r, k, c) == c ? r : r + 1;
}
static double u128_log(u128 v) { return log((double)v); }

/* ---------------- one parameter set ---------------- */
int sv_eval(const shape *s, const sv_par *P, sv_res *r)
{
    memset(r, 0, sizeof *r);
    int E = P->E; double eps = P->eps, eta = P->eta;
    if (E < 2 || E > 5000000 || !(eps > 0 && eps < 0.125) || !(eta > 0 && eta < 1) || P->T < 0 || (P->k <= 0 && P->b < 2)) return 0;
    long T = P->T;
    r->E = E; r->k = P->k; r->T = T; r->eta = eta; r->eps = eps; r->zeta = eta / 4;
    size_t n3 = 3 * (size_t)(E + 1);
    double *logG = calloc(n3, sizeof(double)), *nd = calloc(n3, sizeof(double));
    double *beta = calloc((size_t)E + 1, sizeof(double)), *xe = calloc((size_t)E + 1, sizeof(double));
    u128 *G = NULL;
    if (!logG || !nd || !beta || !xe) { free(logG); free(nd); free(beta); free(xe); return 0; }
    #define LG(l, e) logG[(size_t)(l) * (E + 1) + (e)]
    #define ND(l, e) nd[(size_t)(l) * (E + 1) + (e)]

    /* base b */
    u128 b = 0; double logb;
    if (P->k > 0) {
        if (s->exact) { b = root_ceil(s->cval, P->k); if (b < 2) b = 2; logb = u128_log(b); }
        else {
            double y = s->H / (double)P->k;
            if (y > 36) logb = y;                         /* log ceil(e^y) = y + O(e^-y) */
            else { double x = ceil(exp(y)); if (x < 2) x = 2; b = (u128)x; logb = log(x); }
        }
    } else { b = P->b; logb = log((double)P->b); }
    r->b = b > (u128)UINT64_MAX ? 0 : (uint64_t)b; r->logb = logb;
    int exactdig = s->exact && b >= 2;

    /* (4.3): exponent m = qE + r' puts p^q in G_E and, if r' > 0, one p in G_r' */
    if (exactdig) { G = malloc(n3 * sizeof(u128)); for (size_t i = 0; i < n3; i++) G[i] = 1; }
    double ideal = 0;
    for (int l = 0; l < 3; l++) for (int g = 0; g < s->ng[l]; g++) {
        long m = s->m[l][g], q = m / E, rr = m % E;
        double lpc = s->lp[l][g] * s->cnt[l][g];
        LG(l, E) += q * lpc; if (rr) LG(l, rr) += lpc;
        ideal += (m - 1) * 0.5 * lpc;
        if (G) {
            for (long i = 0; i < q; i++) G[(size_t)l * (E + 1) + E] *= s->p[l][g];
            if (rr) G[(size_t)l * (E + 1) + rr] *= s->p[l][g];
        }
    }
    r->ideal_fin = ideal;
    /* digits n_le of G_le in base b */
    for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) {
        double n;
        if (G) { u128 v = G[(size_t)l * (E + 1) + e]; n = 0; while (v) { v /= b; n++; } }
        else { double x = LG(l, e) / logb; n = 1 + floor(x + 1e-12); }
        ND(l, e) = n < 1 ? 1 : n;
        if (LG(l, e) == 0) r->nempty++;
    }
    free(G);
    /* (4.4), (4.5) */
    r->U0 = (double)E * (E + 1) / 2;
    r->kstar = -1;
    for (int l = 0; l < 3; l++) { double k = 0; for (int e = 1; e <= E; e++) k += e * ND(l, e); r->kl[l] = k; if (k > r->kstar) { r->kstar = k; r->sidx = l; } }
    for (int e = 1; e <= E; e++) {
        double x = (e - 1) / 2.0 - 2 * eps * e; xe[e] = x > 0 ? x : 0;
        beta[e] = T ? floor(T * xe[e] + 1e-9) / T : xe[e];       /* b'_e / T (J0 = 0) */
    }
    r->mu[0] = r->kstar - (r->kstar - r->kl[0]) * (0.5 - eps);
    r->mu[1] = r->mu[2] = r->kstar;
    double ceilmu[3], logh[3];
    r->fin = 0;
    for (int l = 0; l < 3; l++) {
        double degh = 0, lh = 0;
        for (int e = 1; e <= E; e++) { degh += beta[e] * ND(l, e); lh += beta[e] * LG(l, e); }
        ceilmu[l] = T ? ceil(r->mu[l] * T - 1e-9) / T : r->mu[l];
        double Lt = ceilmu[l] + 1 - degh;                          /* L_l / T */
        r->inf[l] = lh + Lt * logb;                                /* (log h_l(z) + L_l log b) / T */
        logh[l] = lh; r->fin += lh;
    }
    r->lstar = 0; r->maxinf = r->inf[0];
    for (int l = 1; l < 3; l++) { if (r->inf[l] < r->inf[r->lstar]) r->lstar = l; if (r->inf[l] > r->maxinf) r->maxinf = r->inf[l]; }
    r->total = r->inf[r->lstar] - r->fin;
    r->target = -r->zeta * s->H;
    r->nu = r->total / s->H;
    r->ok_sum = r->total <= r->target + 1e-12 * (1 + fabs(r->target));
    r->ok_max = r->maxinf <= 3 * s->H;
    r->holds = r->ok_sum && r->ok_max;

    /* the decomposition (exact): see saving.h */
    int ls = r->lstar, sx = r->sidx;
    double alpha = ls == 0 ? 0.5 + eps : 1.0;
    r->heur = (s->R - s->logA[1]) / 2 + (s->H - s->logA[2]) / 2;
    r->d_size = alpha * s->logA[sx] + (1 - alpha) * s->logA[0] - (s->logA[0] + s->H) / 2;
    for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) {
        double coef = (l == sx ? alpha * e : 0) + (l == 0 ? (1 - alpha) * e : 0) - (l == ls ? beta[e] : 0);
        if (coef == 0) continue;
        double slack = ND(l, e) * logb - LG(l, e);
        if (LG(l, e) == 0) r->d_empty += coef * slack; else r->d_partial += coef * slack;
    }
    r->d_norm = logb;
    r->d_rinf = (ceilmu[ls] - r->mu[ls]) * logb;
    double half = 0, xs = 0, bs = 0;
    for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) { half += (e - 1) / 2.0 * LG(l, e); xs += xe[e] * LG(l, e); bs += beta[e] * LG(l, e); }
    r->d_group = ideal - half;
    r->d_efin = half - xs;
    r->d_rfin = xs - bs;
    (void)logh;
    #undef LG
    #undef ND
    free(logG); free(nd); free(beta); free(xe);
    return 1;
}

/* better: meets the bound at infinity first, then the smaller sum */
static int better(const sv_res *a, const sv_res *b, int bset)
{
    if (!bset) return 1;
    if (a->ok_max != b->ok_max) return a->ok_max > b->ok_max;
    return a->total < b->total - 1e-12;
}

long sv_best(const shape *s, double eta, double eps, int Emax, long T, sv_res *best)
{
    long tried = 0; int have = 0;
    sv_res r;
    if (Emax < 2) Emax = 2;
    if (s->exact) {
        u128 prev = 0;
        for (long k = 1; ; k++) {
            u128 b = root_ceil(s->cval, k); if (b < 2) b = 2;
            if (b == prev) { if (b == 2) break; continue; }
            prev = b;
            for (int E = 2; E <= Emax; E++) {
                sv_par P = { eta, eps, E, k, 0, T };
                if (!sv_eval(s, &P, &r)) continue;
                tried++;
                if (better(&r, best, have)) { *best = r; have = 1; }
            }
            if (b == 2) break;
        }
    } else {
        static const uint64_t grid[] = { 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 24, 32, 64, 128, 256, 1024, 65536, 4294967296ULL };
        for (size_t i = 0; i < sizeof grid / sizeof grid[0]; i++) {
            if (log((double)grid[i]) > s->H + 1e-9 && i) break;
            for (int E = 2; E <= Emax; E++) {
                sv_par P = { eta, eps, E, 0, grid[i], T };
                if (!sv_eval(s, &P, &r)) continue;
                tried++;
                if (better(&r, best, have)) { *best = r; have = 1; }
            }
        }
    }
    return have ? tried : 0;
}

int sv_recipe(const shape *s, double eta, long T, sv_res *r)
{
    double eps = eta / 1000;
    int E = (int)ceil(3 / eps - 1e-9);
    double U0 = (double)E * (E + 1) / 2;
    long k = (long)ceil((U0 + 2) / eps - 1e-9);
    sv_par P = { eta, eps, E, k, 0, T };
    return sv_eval(s, &P, r);
}

double sv_recipe_height(double eta, double *k_out)
{
    double eps = eta / 1000;
    int E = (int)ceil(3 / eps - 1e-9);
    double U0 = (double)E * (E + 1) / 2;
    double k = ceil((U0 + 2) / eps - 1e-9);
    if (k_out) *k_out = k;
    double h1 = k * log(2.0), h2 = (U0 * log(k + 1) + (k + U0 + 2) * log(3.0) + 1) / eps;
    return h1 > h2 ? h1 : h2;
}

/* ---------------- crossover ---------------- */
typedef int (*cond_fn)(const shape *, double, int, sv_res *);
static int c_free(const shape *s, double eta, int Emax, sv_res *r) { return sv_best(s, eta, eta / 1000, Emax, 0, r) && r->holds; }
static int c_neg(const shape *s, double eta, int Emax, sv_res *r) { return sv_best(s, eta, eta / 1000, Emax, 0, r) && r->ok_max && r->total < 0; }
static int c_recipe(const shape *s, double eta, int Emax, sv_res *r) { (void)Emax; return sv_recipe(s, eta, 0, r) && r->holds; }

/* least lambda in [1, lam_max] with cond: a scan in steps of 10^(1/16), then bisection in log lambda */
static double least_scale(const shape *s, double eta, int Emax, double lam_max, cond_fn cond, sv_res *at)
{
    shape sc; sv_res r;
    if (cond(s, eta, Emax, &r)) { *at = r; return 1; }
    double lo = 1, step = pow(10, 1.0 / 16);
    for (double lam = step; lam <= lam_max * 1.0000001; lam *= step) {
        shape_scale(s, lam, &sc);
        if (cond(&sc, eta, Emax, &r)) {
            double a = lo, b = lam; sv_res rb = r;
            for (int it = 0; it < 40 && b / a > 1 + 1e-9; it++) {
                double mid = sqrt(a * b);
                shape_scale(s, mid, &sc);
                if (cond(&sc, eta, Emax, &r)) { b = mid; rb = r; } else a = mid;
            }
            *at = rb; return b;
        }
        lo = lam;
    }
    memset(at, 0, sizeof *at);
    return INFINITY;
}

void sv_crossover(const shape *s, double eta, int Emax, double lam_max, sv_cross *x)
{
    memset(x, 0, sizeof *x);
    x->H0 = s->H; x->eta = eta;
    sv_res tmp;
    x->lam_free = least_scale(s, eta, Emax, lam_max, c_free, &x->at_free);
    x->lam_neg = least_scale(s, eta, Emax, lam_max, c_neg, &tmp);
    if (3000 / eta <= 40000) x->lam_recipe = least_scale(s, eta, Emax, lam_max, c_recipe, &x->at_recipe);
    else x->lam_recipe = NAN;                      /* eta < 0.075: E = ceil(3000/eta) too long to scan */
    x->H_free = x->lam_free * s->H; x->H_neg = x->lam_neg * s->H; x->H_recipe = x->lam_recipe * s->H;
    x->H_42 = sv_recipe_height(eta, NULL);
}

/* ---------------- reports ---------------- */
static const char *num(double v)
{
    static char buf[8][40]; static int k;
    char *b = buf[k++ & 7];
    if (v == 0) v = 0;
    if (fabs(v) < 1e6) snprintf(b, 40, "%+.4f", v); else snprintf(b, 40, "%+.4e", v);
    return b;
}

void sv_print_decomp(FILE *o, const sv_res *r, double H)
{
    const char *bl[3] = { "a", "b", "c" };
    fprintf(o, "    %-58s %14s %10s\n", "per unit T", "nats", "x H");
    #define ROW(name, v) fprintf(o, "    %-58s %14s %10.4f\n", name, num(v), (v) / H)
    ROW("heuristic (R - log B)/2   [Section 4: \"about (H - R)/2\"]", r->heur);
    ROW("eps share of mu_1 and size terms", r->d_size);
    char s[120];
    snprintf(s, sizeof s, "empty factors: %d of the %d G_le are 1, each a whole digit", r->nempty, 3 * r->E);
    ROW(s, r->d_empty);
    ROW("room left in the top digit of the G_le > 1", r->d_partial);
    ROW("normalisation: the T extra degrees in L_l, log b", r->d_norm);
    ROW("rounding ceil(mu T) at infinity", r->d_rinf);
    ROW("E-grouping loss at p | abc: (ceil(m/E) - 1) log p / 2", r->d_group);
    ROW("eps loss at p | abc: the 2 eps e in b_e", r->d_efin);
    ROW("rounding floor(T x_e) at p | abc", r->d_rfin);
    fprintf(o, "    %-58s %14s\n", "", "----------");
    ROW("sum over places of min_l log||S_l||_v", r->total);
    ROW("needed by (2.1): <= -zeta H, zeta = eta/4", r->target);
    snprintf(s, sizeof s, "max_l log||S_l||_inf (block %s attains the min)", bl[r->lstar]);
    ROW(s, r->maxinf);
    ROW("needed by (2.1): <= 3 H", 3 * H);
    #undef ROW
    double sum = r->heur + r->d_size + r->d_empty + r->d_partial + r->d_norm + r->d_rinf + r->d_group + r->d_efin + r->d_rfin;
    fprintf(o, "    (the rows above add up to the sum: difference %.2e)\n", sum - r->total);
}

void sv_print_line(FILE *o, const sv_res *r, double H)
{
    char bs[40];
    if (r->b) snprintf(bs, sizeof bs, "%llu", (unsigned long long)r->b); else snprintf(bs, sizeof bs, "e^%.4g", r->logb);
    fprintf(o, "E = %d, b = %s%s: sum/T = %s = %.4f H, needed <= %.4f H; max at inf %.3f H %s 3H  ->  %s",
            r->E, bs, r->k > 0 ? "" : " (given)", num(r->total), r->total / H, -r->zeta, r->maxinf / H, r->ok_max ? "<=" : ">",
            r->holds ? "(2.1) HOLDS" : "(2.1) FAILS");
}
