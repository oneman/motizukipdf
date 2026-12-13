/* triple.c — see triple.h */
#include "triple.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---------------- integers with factorisations ---------------- */
void fint_init(fint *x) { bn_init(&x->v); memset(&x->f, 0, sizeof x->f); x->logv = 0; x->hasv = 1; }
void fint_clear(fint *x) { bn_clear(&x->v); memset(&x->f, 0, sizeof x->f); }

static int factor_bn(const bn *v, factors *f, char *err, int errlen)
{
    memset(f, 0, sizeof *f);
    if (bn_fits_i64(v) && bn_sgn(v) > 0) { factor((uint64_t)bn_get_i64(v), f); return 1; }
    bn t = BN_INIT; bn_set(&t, v);
    for (uint64_t p = 2; p < 2000000 && !bn_fits_i64(&t); p += (p == 2 ? 1 : 2)) {
        if (bn_mod_u64(&t, p)) continue;
        if (!is_prime(p)) continue;
        int e = 0;
        while (bn_mod_u64(&t, p) == 0) { bn_divmod_u32(&t, &t, (uint32_t)p); e++; }
        factors_add(f, p, e);
    }
    if (!bn_fits_i64(&t)) {
        snprintf(err, errlen, "cannot factor this many digits; give the number in factored form, e.g. 2^5*3*7^2");
        bn_clear(&t); return 0;
    }
    factors g; factor((uint64_t)bn_get_i64(&t), &g); factors_merge(f, &g);
    bn_clear(&t);
    return 1;
}

int fint_parse(fint *x, const char *s, char *err, int errlen)
{
    int factored = 0;
    for (const char *q = s; *q; q++) if (*q == '^' || *q == '*' || (unsigned char)*q == 0xC2) factored = 1;
    memset(&x->f, 0, sizeof x->f);
    x->hasv = 1;
    if (!factored) {
        if (!bn_parse(&x->v, s) || bn_sgn(&x->v) <= 0) { snprintf(err, errlen, "'%s' is not a positive integer", s); return 0; }
        x->logv = bn_log(&x->v);
        return factor_bn(&x->v, &x->f, err, errlen);
    }
    bn_set_u64(&x->v, 1);
    x->logv = 0;
    const char *q = s;
    while (*q) {
        char *end; unsigned long long p = strtoull(q, &end, 10);
        if (end == q) { snprintf(err, errlen, "cannot read '%s'", s); return 0; }
        q = end; long e = 1;
        if (*q == '^') { q++; e = strtol(q, &end, 10); if (end == q || e < 0) { snprintf(err, errlen, "bad exponent in '%s'", s); return 0; } q = end; }
        if (p == 1) { /* allow a leading 1 */ }
        else if (!is_prime(p)) { snprintf(err, errlen, "%llu is not prime (factored input needs primes)", p); return 0; }
        else if (e > 0) { factors_add(&x->f, p, e); x->logv += e * log((double)p); }
        if (*q == '*' || *q == 'x' || *q == '.') q++;
        else if ((unsigned char)q[0] == 0xC2 && (unsigned char)q[1] == 0xB7) q += 2;
        else if (*q) { snprintf(err, errlen, "unexpected '%c' in '%s'", *q, s); return 0; }
    }
    if (x->logv > FINT_MAXLOG) { x->hasv = 0; return 1; }
    for (int i = 0; i < x->f.n; i++) { bn mm = BN_INIT; bn_pow_u64(&mm, x->f.p[i], (unsigned long)x->f.e[i]); bn_mul(&x->v, &x->v, &mm); bn_clear(&mm); }
    return 1;
}

void fint_sprint(char *buf, int len, const fint *x)
{
    char f[512]; sprint_factors(f, sizeof f, &x->f);
    char v[96];
    if (x->hasv) bn_sprint(v, sizeof v, &x->v, 40); else snprintf(v, sizeof v, "e^%.6g", x->logv);
    if (x->f.n == 0 || (x->f.n == 1 && x->f.e[0] == 1)) snprintf(buf, len, "%s", v);
    else snprintf(buf, len, "%s = %s", v, f);
}

/* ---------------- triples ---------------- */
void triple_init(triple *t) { memset(t, 0, sizeof *t); for (int i = 0; i < 3; i++) fint_init(&t->x[i]); bn_init(&t->rad); }
void triple_clear(triple *t) { for (int i = 0; i < 3; i++) fint_clear(&t->x[i]); bn_clear(&t->rad); }

static int triple_finish(triple *t, char *err, int errlen)
{
    int swap = (t->x[0].hasv && t->x[1].hasv) ? bn_cmp(&t->x[0].v, &t->x[1].v) > 0 : t->x[0].logv > t->x[1].logv;
    if (swap) { fint tmp = t->x[0]; t->x[0] = t->x[1]; t->x[1] = tmp; }
    for (int i = 0; i < t->x[0].f.n; i++)
        for (int j = 0; j < t->x[1].f.n; j++)
            if (t->x[0].f.p[i] == t->x[1].f.p[j]) { snprintf(err, errlen, "a and b share the prime %llu; the paper's triples are coprime", (unsigned long long)t->x[0].f.p[i]); return 0; }
    bn_set_u64(&t->rad, 1);
    for (int l = 0; l < 3; l++) for (int i = 0; i < t->x[l].f.n; i++) { bn p = BN_INIT; bn_set_u64(&p, t->x[l].f.p[i]); bn_mul(&t->rad, &t->rad, &p); bn_clear(&p); }
    t->H = t->x[2].logv; t->R = bn_log(&t->rad); t->loga = t->x[0].logv;
    t->q = t->R > 0 ? t->H / t->R : INFINITY;
    int j = 0;
    if (t->x[2].hasv) { size_t bits = bn_bits(&t->x[2].v); while ((size_t)1 << (j + 1) <= bits - 1) j++; }   /* c >= 2^k <=> bits >= k+1 */
    else { double l2 = t->H / log(2.0); while (pow(2.0, j + 1) <= l2) j++; }
    t->jI = j;
    return 1;
}

int triple_parse(triple *t, const char *a, const char *b, const char *c, char *err, int errlen)
{
    if (!fint_parse(&t->x[0], a, err, errlen) || !fint_parse(&t->x[1], b, err, errlen)) return 0;
    bn sum = BN_INIT;
    if (!t->x[0].hasv || !t->x[1].hasv) {
        if (!t->nonsum || !c || !*c) { snprintf(err, errlen, "inputs this large are only accepted as hypothetical sizes (--hypothetical a b c)"); return 0; }
        if (!fint_parse(&t->x[2], c, err, errlen)) return 0;
        t->nonsum = 1; return triple_finish(t, err, errlen);
    }
    bn_add(&sum, &t->x[0].v, &t->x[1].v);
    if (c && *c) {
        if (!fint_parse(&t->x[2], c, err, errlen)) { bn_clear(&sum); return 0; }
        if ((!t->x[2].hasv || bn_cmp(&sum, &t->x[2].v) != 0) && !t->nonsum) { char s[96]; bn_sprint(s, sizeof s, &sum, 40); snprintf(err, errlen, "a + b = %s, not the given c", s); bn_clear(&sum); return 0; }
    } else {
        bn_set(&t->x[2].v, &sum); t->x[2].logv = bn_log(&sum); t->x[2].hasv = 1;
        if (!factor_bn(&sum, &t->x[2].f, err, errlen)) { bn_clear(&sum); return 0; }
    }
    t->nonsum = !t->x[2].hasv || bn_cmp(&sum, &t->x[2].v) != 0;
    bn_clear(&sum);
    return triple_finish(t, err, errlen);
}

int triple_set_u64(triple *t, uint64_t a, uint64_t b, char *err, int errlen)
{
    if (!a || !b || a + b < a || a + b >= (1ULL << 63)) { snprintf(err, errlen, "need 1 <= a, b and a + b < 2^63"); return 0; }
    uint64_t v[3] = { a, b, a + b };
    for (int i = 0; i < 3; i++) { bn_set_u64(&t->x[i].v, v[i]); factor(v[i], &t->x[i].f); t->x[i].logv = log((double)v[i]); t->x[i].hasv = 1; }
    return triple_finish(t, err, errlen);
}

int triple_exceptional(const triple *t, double eta) { return t->R <= (1 - eta) * t->H; }

void triple_print(FILE *o, const triple *t)
{
    char s[3][700], r[96];
    for (int i = 0; i < 3; i++) fint_sprint(s[i], sizeof s[i], &t->x[i]);
    bn_sprint(r, sizeof r, &t->rad, 40);
    fprintf(o, "  a = %s\n  b = %s\n  c = %s\n", s[0], s[1], s[2]);
    if (t->nonsum) fprintf(o, "  *** HYPOTHETICAL: a + b != c.  Only the factorisations and sizes enter Section 4.3, so this shows\n"
                              "  *** the construction in the regime the proof needs (H much larger than k U0); it is not a triple.\n");
    fprintf(o, "  rad(abc) = %s\n", r);
    fprintf(o, "  H = log c = %.6f,  R = log rad(abc) = %.6f,  quality q = H/R = %.6f\n", t->H, t->R, t->q);
    fprintf(o, "  c lies in I_%d = [2^(2^%d), 2^(2^%d))   (Section 1.3: the dyadic interval [2^%d, 2^%d) for log c / log 2)\n", t->jI, t->jI, t->jI + 1, t->jI, t->jI + 1);
    double eta = 1 - t->R / t->H;
    if (eta > 0) fprintf(o, "  exceptional for every eta <= 1 - R/H = %.6f, i.e. c >= rad(abc)^(1+eps) for eps <= %.6f\n", eta, t->H / t->R - 1);
    else fprintf(o, "  not exceptional at any level eta > 0 (c <= rad(abc))\n");
}

/* ---------------- Section 4 ---------------- */
void probe_init(probe_run *p) { memset(p, 0, sizeof *p); bn_init(&p->base); }
void probe_clear(probe_run *p)
{
    for (int l = 0; l < 3; l++) {
        if (p->G[l]) for (int e = 0; e <= p->E; e++) bn_clear(&p->G[l][e]);
        free(p->G[l]); free(p->nd[l]); free(p->var0[l]); free(p->logG[l]);
    }
    if (p->z) for (int i = 0; i < p->f; i++) bn_clear(&p->z[i]);
    free(p->z); free(p->be); free(p->bpe); free(p->ve); free(p->pr); free(p->pl); free(p->pv);
    bn_clear(&p->base);
    memset(p, 0, sizeof *p);
}

static double lchoose(double n, double k) { if (k < 0 || k > n) return -INFINITY; return lgamma(n + 1) - lgamma(k + 1) - lgamma(n - k + 1); }
static double lse(double a, double b) { if (a == -INFINITY) return b; if (b == -INFINITY) return a; double m = a > b ? a : b; return m + log(exp(a - m) + exp(b - m)); }

/* exponent of the prime f->p[i] in G_{le} */
static long gexp(const factors *f, int i, int e, int E) { long m = f->e[i]; if (e == E) return m / E; return (m % E) == e ? 1 : 0; }

int probe_build(probe_run *p, const triple *t, double eta, double eps, int E, long k, int T, int J0, char *err, int errlen)
{
    probe_clear(p);
    bn_init(&p->base);
    if (eta <= 0 || eta >= 1) { snprintf(err, errlen, "need 0 < eta < 1"); return 0; }
    if (eps <= 0) { eps = eta / 1000; p->paper = 1; }
    if (E <= 0) E = (int)ceil(3 / eps - 1e-12);
    if (E < 2 || E > 2000000) { snprintf(err, errlen, "E = %d is out of range (2..2000000)", E); return 0; }
    if (k < 1 || T < 1 || J0 < 0 || J0 > 1) { snprintf(err, errlen, "need k >= 1, T >= 1 and J0 in {0, 1} (the paper's rho makes J0 = 0 at every feasible T)"); return 0; }
    p->eta = eta; p->eps = eps; p->E = E; p->k = k; p->T = T; p->J0 = J0;
    p->zeta = eta / 4; p->rho = (double)J0 / T;

    /* (4.3): divide each prime exponent by E with remainder; G_{lE} gets p^q, G_{lr} one copy of p */
    double maxlogG = 0;
    for (int l = 0; l < 3; l++) {
        p->logG[l] = calloc((size_t)E + 1, sizeof(double)); p->nd[l] = calloc((size_t)E + 1, sizeof(int)); p->var0[l] = calloc((size_t)E + 1, sizeof(int));
        const factors *f = &t->x[l].f;
        for (int i = 0; i < f->n; i++) {
            long m = f->e[i], q = m / E, r = m % E;
            p->logG[l][E] += q * log((double)f->p[i]);
            if (r) p->logG[l][r] += log((double)f->p[i]);
        }
        for (int e = 1; e <= E; e++) if (p->logG[l][e] > maxlogG) maxlogG = p->logG[l][e];
    }
    p->bigmode = !(t->x[0].hasv && t->x[1].hasv && t->x[2].hasv) || maxlogG > 2.0e5 || E > 20000;
    if (p->bigmode && J0) { snprintf(err, errlen, "these sizes are handled with exponents and logarithms only, which needs J0 = 0"); return 0; }
    if (!p->bigmode) {
        for (int l = 0; l < 3; l++) {
            p->G[l] = malloc(sizeof(bn) * (size_t)(E + 1));
            for (int e = 0; e <= E; e++) { bn_init(&p->G[l][e]); bn_set_u64(&p->G[l][e], 1); }
            const factors *f = &t->x[l].f;
            for (int i = 0; i < f->n; i++) {
                long m = f->e[i], q = m / E, r = m % E;
                bn pp = BN_INIT;
                if (q) { bn_pow_u64(&pp, f->p[i], (unsigned long)q); bn_mul(&p->G[l][E], &p->G[l][E], &pp); }
                if (r) { bn_set_u64(&pp, f->p[i]); bn_mul(&p->G[l][r], &p->G[l][r], &pp); }
                bn_clear(&pp);
            }
        }
    }
    p->sumlogG = 0;
    for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) p->sumlogG += p->logG[l][e];
    p->excess_bound = t->R + eps * t->H;

    /* Section 4.2: base b = ceil(exp(H/k)) = ceil(c^(1/k)) and digits */
    if (!p->bigmode) {
        bn_root_ceil(&p->base, &t->x[2].v, (unsigned)k);
        if (bn_cmp_i64(&p->base, 2) < 0) bn_set_u64(&p->base, 2);
        p->logb = bn_log(&p->base);
    } else {
        double x = exp(t->H / k);
        if (t->H / k > 36) {           /* log ceil(e^y) = y + O(e^-y): keep the base as its logarithm */
            bn_set_u64(&p->base, 0); p->logb = t->H / k;
            goto digits;
        }
        double cx = ceil(x);
        if (cx - x < 1e-6 * x * 1e-9 || cx - x > 1 - 1e-6) snprintf(p->note, sizeof p->note, "exp(H/k) is within rounding of an integer; the base may be off by one");
        if (cx < 2) cx = 2;
        bn_set_u64(&p->base, (uint64_t)cx);
        p->logb = log(cx);
    }
digits:;
    long f = 1;
    for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) {
        int n = 0;
        if (!p->bigmode) { bn g = BN_INIT; bn_set(&g, &p->G[l][e]); while (bn_sgn(&g) > 0) { bn_divmod(&g, NULL, &g, &p->base); n++; } bn_clear(&g); }
        else {
            double r = p->logG[l][e] / p->logb;
            n = 1 + (int)floor(r + 1e-12);
            if (r > 0 && fabs(r - floor(r + 0.5)) < 1e-9) snprintf(p->note, sizeof p->note, "a digit count sits on a boundary of base b; it may be off by one");
        }
        p->nd[l][e] = n ? n : 1; p->var0[l][e] = (int)f; f += p->nd[l][e];
    }
    p->f = (int)(f > 2000000000L ? 2000000000L : f);
    if (!p->bigmode) {
        p->z = malloc(sizeof(bn) * (size_t)f);
        for (long i = 0; i < f; i++) bn_init(&p->z[i]);
        bn_set(&p->z[0], &p->base);
        for (int l = 0; l < 3; l++) for (int e = 1; e <= E; e++) {
            bn g = BN_INIT, r = BN_INIT; bn_set(&g, &p->G[l][e]);
            for (int j = 0; j < p->nd[l][e]; j++) { bn_divmod(&g, &r, &g, &p->base); bn_set(&p->z[p->var0[l][e] + j], &r); }
            bn_clear(&g); bn_clear(&r);
        }
        /* a_l(z) = A_l, evaluating the digit polynomials g_{le}(t) = sum_j t_{lej} t_b^j */
        for (int l = 0; l < 3; l++) {
            bn acc = BN_INIT; bn_set_u64(&acc, 1); int ok = 1;
            for (int e = 1; e <= E; e++) {
                bn g = BN_INIT, pw = BN_INIT, term = BN_INIT; bn_set_u64(&pw, 1);
                for (int j = 0; j < p->nd[l][e]; j++) { bn_mul(&term, &p->z[p->var0[l][e] + j], &pw); bn_add(&g, &g, &term); bn_mul(&pw, &pw, &p->base); }
                if (bn_cmp(&g, &p->G[l][e]) != 0) ok = 0;
                if (bn_cmp_i64(&g, 1) != 0) { bn_pow(&term, &g, (unsigned long)e); bn_mul(&acc, &acc, &term); }
                bn_clear(&g); bn_clear(&pw); bn_clear(&term);
            }
            p->ok_apoly[l] = ok && bn_cmp(&acc, &t->x[l].v) == 0;
            bn_clear(&acc);
        }
    } else for (int l = 0; l < 3; l++) p->ok_apoly[l] = -1;
    /* (4.4) */
    p->U0 = (long)E * (E + 1) / 2; p->kstar = 0;
    for (int l = 0; l < 3; l++) { long s = 0; for (int e = 1; e <= E; e++) s += (long)e * p->nd[l][e]; p->kl[l] = s; if (s > p->kstar) p->kstar = s; }

    /* (4.5) */
    p->be = calloc((size_t)E + 1, sizeof(long)); p->bpe = calloc((size_t)E + 1, sizeof(long)); p->ve = calloc((size_t)E + 1, sizeof(long));
    for (int e = 1; e <= E; e++) {
        double x = (e - 1) / 2.0 - 2 * eps * e;
        p->be[e] = x > 0 ? (long)floor(T * x + 1e-9) : 0;
        p->bpe[e] = p->be[e] - 2L * J0 > 0 ? p->be[e] - 2L * J0 : 0;
        p->ve[e] = p->bpe[e] - J0 > 0 ? p->bpe[e] - J0 : 0;
    }
    for (int l = 0; l < 3; l++) {
        double lh = 0; long dg = 0;
        for (int e = 1; e <= E; e++) { lh += p->bpe[e] * p->logG[l][e]; dg += p->bpe[e] * p->nd[l][e]; }
        p->logh[l] = lh; p->degh[l] = dg;
    }
    p->mu[0] = p->kstar - (p->kstar - p->kl[0]) * (0.5 - eps);
    p->mu[1] = p->mu[2] = (double)p->kstar;
    for (int l = 0; l < 3; l++) p->L[l] = (long)ceil(p->mu[l] * T - 1e-9) + T - p->degh[l];
    p->logd = lchoose((double)J0 + f, (double)f);
    p->logr = -INFINITY;
    for (int l = 0; l < 3; l++) p->logr = lse(p->logr, lchoose((double)p->L[l] + f, (double)f));
    p->log_aspect = p->logr - p->logd;

    /* local norms.  Entries are [u^J] h_l(z+u) (z+u)^I with |I| <= L_l, |J| <= J0. */
    double logb = p->logb;
    /* rational S_l = sum_e b'_e g'_{le}(b) / G_{le}  (J0 = 1: the coefficient of u_b in h_l(z+u) is h_l(z) S_l) */
    double logS[3] = { -INFINITY, -INFINITY, -INFINITY };
    rat Sl[3];
    for (int l = 0; l < 3; l++) {
        rat_init(&Sl[l]);
        if (!J0) continue;
        for (int e = 1; e <= E; e++) {
            if (!p->bpe[e] || p->nd[l][e] < 2) continue;
            bn gp = BN_INIT, pw = BN_INIT, term = BN_INIT; bn_set_u64(&pw, 1);
            for (int j = 1; j < p->nd[l][e]; j++) { bn_mul(&term, &p->z[p->var0[l][e] + j], &pw); bn_mul_i64(&term, &term, j); bn_add(&gp, &gp, &term); bn_mul(&pw, &pw, &p->base); }
            bn_mul_i64(&gp, &gp, p->bpe[e]);
            rat q; rat_init(&q); bn_set(&q.n, &gp); bn_set(&q.d, &p->G[l][e]);
            { bn g = BN_INIT; bn_gcd(&g, &q.n, &q.d); if (!bn_is_zero(&g)) { bn_divmod(&q.n, NULL, &q.n, &g); bn_divmod(&q.d, NULL, &q.d, &g); } bn_clear(&g); }
            rat_add(&Sl[l], &Sl[l], &q); rat_clear(&q);
            bn_clear(&gp); bn_clear(&pw); bn_clear(&term);
        }
        if (!rat_is_zero(&Sl[l])) logS[l] = bn_log(&Sl[l].n) - bn_log(&Sl[l].d);
    }
    for (int l = 0; l < 3; l++) {
        double L = (double)p->L[l], lh = p->logh[l];
        if (!J0) { p->inf_lo[l] = p->inf_hi[l] = lh + L * logb; continue; }
        double lo = lh + L * logb, hi = lo;
        /* digit variables: |h_{e_k}| = b'_e b^j h / G_e */
        for (int e = 1; e <= E; e++) {
            if (!p->bpe[e]) continue;
            for (int j = 0; j < p->nd[l][e]; j++) {
                double lc = log((double)p->bpe[e]) + j * logb + lh - p->logG[l][e];
                if (lc + L * logb > lo) lo = lc + L * logb;
                double up = L * logb + lse(lc, lh + log(L) - logb);
                if (up > hi) hi = up;
            }
        }
        /* base variable: exact value h b^(L-1) (S b + L) at I = L e_b, and the same as upper bound */
        double sb = logS[l] + logb;
        double v = lh + (L - 1) * logb + lse(sb, log(L));
        if (v > lo) lo = v;
        if (v > hi) hi = v;
        p->inf_lo[l] = lo; p->inf_hi[l] = hi;
    }
    /* finite places: only primes of abc, owned by the probe whose entry they divide */
    int np = 0; for (int l = 0; l < 3; l++) np += t->x[l].f.n;
    p->pr = calloc((size_t)np + 1, sizeof(uint64_t)); p->pl = calloc((size_t)np + 1, sizeof(int)); p->pv = calloc((size_t)np + 1, sizeof(double));
    p->nprimes = 0; p->fin_saving = 0;
    for (int l = 0; l < 3; l++) for (int i = 0; i < t->x[l].f.n; i++) {
        uint64_t q = t->x[l].f.p[i];
        i128 vh = 0; for (int e = 1; e <= E; e++) if (p->bpe[e]) vh += (i128)p->bpe[e] * gexp(&t->x[l].f, i, e, E);
        i128 v = vh;
        if (J0) {
            int vb = bn_val(&p->base, q);
            for (int e = 1; e <= E; e++) {
                if (!p->bpe[e]) continue;
                long vb_e = val_p64((uint64_t)p->bpe[e], q), vg = gexp(&t->x[l].f, i, e, E);
                for (int j = 0; j < p->nd[l][e]; j++) { i128 c = vb_e + (i128)j * vb + vh - vg; if (c < v) v = c; }
            }
            if (!rat_is_zero(&Sl[l])) { i128 c = vh + bn_val(&Sl[l].n, q) - bn_val(&Sl[l].d, q); if (c < v) v = c; }
        }
        p->pr[p->nprimes] = q; p->pl[p->nprimes] = l; p->pv[p->nprimes] = (double)v; p->nprimes++;
        p->fin_saving += (double)v * log((double)q);
    }
    for (int l = 0; l < 3; l++) rat_clear(&Sl[l]);
    double mlo = p->inf_lo[0], mhi = p->inf_hi[0];
    for (int l = 1; l < 3; l++) { if (p->inf_lo[l] < mlo) mlo = p->inf_lo[l]; if (p->inf_hi[l] < mhi) mhi = p->inf_hi[l]; }
    p->total_lo = mlo - p->fin_saving; p->total_hi = mhi - p->fin_saving;
    p->target = -p->zeta * T * t->H;
    double H = t->H, la = t->loga, lb = t->x[1].logv;
    p->paper_inf1 = T * ((H + la) / 2 + 3 * eps * H);
    p->paper_fin = T * (0.5 * (la + lb + H - t->R) - 10 * eps * H);
    p->paper_total = T * (0.5 * (t->R - H) + 13 * eps * H + 0.5 * log(2.0));
    /* hypotheses of Section 4.1 and 4.3 */
    p->need_k = (p->U0 + 2) / eps;
    p->hyp_k = k >= p->need_k;
    p->hyp_rho = 3 * p->rho + 1.0 / T <= eps;
    p->hyp_hmin1 = H >= k * log(2.0);
    double h2 = (p->U0 * log(k + 1.0) + (k + p->U0 + 2) * log(3.0) + 1) / eps;
    p->hyp_hmin2 = H >= h2;
    p->need_H = h2 > k * log(2.0) ? h2 : k * log(2.0);
    return 1;
}

static void pr_G(FILE *o, const probe_run *p, int l)
{
    int shown = 0, ones = 0;
    for (int e = 1; e <= p->E; e++) {
        if (p->logG[l][e] == 0) { ones++; continue; }
        if (shown >= 12) { shown++; continue; }
        char s[96];
        if (p->G[l]) bn_sprint(s, sizeof s, &p->G[l][e], 24); else snprintf(s, sizeof s, "e^%.6g", p->logG[l][e]);
        fprintf(o, "%s G_%d,%d = %s (%d digit%s)", shown ? "," : "", l + 1, e, s, p->nd[l][e], p->nd[l][e] > 1 ? "s" : "");
        shown++;
    }
    fprintf(o, "%s%s  [%d of the %d factors are 1]\n", shown ? "" : " (all 1)", shown > 12 ? ", ..." : "", ones, p->E);
}

/* numbers in the probe tables: fixed point while readable, exponent form beyond */
static const char *fx(double v)
{
    static char buf[8][40]; static int k;
    char *b = buf[k++ & 7];
    if (v == 0) v = 0;
    if (fabs(v) < 1e7) snprintf(b, 40, "%.4f", v); else snprintf(b, 40, "%.6e", v);
    return b;
}
void probe_print(FILE *o, const probe_run *p, const triple *t, int verbose)
{
    const char *nm[3] = { "a", "b", "c" };
    double T = p->T;
    fprintf(o, "\n== Section 4.2  E-grouping and digit coordinates ==\n");
    fprintf(o, "  eta = %g, eps = %g%s, E = %d%s, k = %ld, T = %d, J0 = %d\n", p->eta, p->eps, p->paper ? " (paper: eta/1000)" : "",
            p->E, p->paper ? " (paper: ceil(3/eps))" : "", p->k, p->T, p->J0);
    for (int l = 0; l < 3; l++) { fprintf(o, "  %s:", nm[l]); pr_G(o, p, l); }
    fprintf(o, "  (4.3): sum log G_{le} = %.4f <= R + eps H = %.4f : %s\n", p->sumlogG, p->excess_bound, p->sumlogG <= p->excess_bound + 1e-9 ? "yes" : "NO (E too small for this eps)");
    char bs[96];
    if (bn_is_zero(&p->base)) snprintf(bs, sizeof bs, "ceil(e^%.6g)", p->logb); else bn_sprint(bs, sizeof bs, &p->base, 30);
    fprintf(o, "  base b = ceil(c^(1/k)) = %s;  tuple z in Z^f with f = %d coordinates\n", bs, p->f);
    if (verbose && p->f <= 40 && p->z) {
        fprintf(o, "  z = (");
        for (int i = 0; i < p->f; i++) { char s[64]; bn_sprint(s, sizeof s, &p->z[i], 16); fprintf(o, "%s%s", i ? ", " : "", s); }
        fprintf(o, ")\n");
    }
    if (p->bigmode) fprintf(o, "  (sizes too large for bignums: digit counts and norms come from exponents and logarithms; a_l(z) = A_l not evaluated)\n");
    else fprintf(o, "  digit polynomials g_le(t) = sum_j t_lej t_b^j and a_l = prod_e g_le^e:  a(z) = a %s, b(z) = b %s, c(z) = c %s\n",
            p->ok_apoly[0] ? "ok" : "FAIL", p->ok_apoly[1] ? "ok" : "FAIL", p->ok_apoly[2] ? "ok" : "FAIL");
    if (p->note[0]) fprintf(o, "  note: %s\n", p->note);
    fprintf(o, "  (4.4): degrees k_l = deg a_l = sum_e e n_le:  k_a = %ld, k_b = %ld, k_c = %ld;  k* = %ld, U0 = E(E+1)/2 = %ld\n",
            p->kl[0], p->kl[1], p->kl[2], p->kstar, p->U0);

    fprintf(o, "\n== Section 4.3  integral probes and the balance of norms ==\n");
    if (verbose && p->E <= 12) {
        fprintf(o, "  e   :"); for (int e = 1; e <= p->E; e++) fprintf(o, " %5d", e); fprintf(o, "\n");
        fprintf(o, "  b_e :"); for (int e = 1; e <= p->E; e++) fprintf(o, " %5ld", p->be[e]); fprintf(o, "   b_e = floor(T max(0, (e-1)/2 - 2 eps e))\n");
        fprintf(o, "  b'_e:"); for (int e = 1; e <= p->E; e++) fprintf(o, " %5ld", p->bpe[e]); fprintf(o, "   b'_e = max(0, b_e - 2 J0)\n");
        fprintf(o, "  v_e :"); for (int e = 1; e <= p->E; e++) fprintf(o, " %5ld", p->ve[e]); fprintf(o, "   v_e = max(0, b'_e - J0)\n");
    }
    for (int l = 0; l < 3; l++)
        fprintf(o, "  probe S_%d (for %s): h_%d = prod g^b'_e has degree %ld, log h(z) = %s;  mu = %s, L = ceil(mu T) + T - deg h = %ld\n",
                l + 1, nm[l], l + 1, p->degh[l], fx(p->logh[l]), fx(p->mu[l]), p->L[l]);
    fprintf(o, "  shape: d = C(J0+f, f) columns = e^%.2f, r = sum_l C(L_l+f, f) rows = e^%.2f, aspect log(r/d) = %.2f\n", p->logd, p->logr, p->log_aspect);
    fprintf(o, "  rows of block l are indexed by |I| <= L_l, columns by |J| <= J0; entry = [u^J] h_l(z+u)(z+u)^I   (4.6)\n");
    fprintf(o, "\n  %-8s %16s  %16s  %16s  %13s   (all divided by T)\n", "place", "log||S_a||", "log||S_b||", "log||S_c||", "min");
    double mi = INFINITY; for (int l = 0; l < 3; l++) if (p->inf_hi[l] < mi) mi = p->inf_hi[l];
    if (p->J0 == 0)
        fprintf(o, "  %-8s %16s  %16s  %16s  %13s   exact: log h_l(z) + L_l log b\n", "inf", fx(p->inf_lo[0] / T), fx(p->inf_lo[1] / T), fx(p->inf_lo[2] / T), fx(mi / T));
    else {
        fprintf(o, "  inf  [%7.3f,%7.3f] [%7.3f,%7.3f] [%7.3f,%7.3f]  %10.4f   bracket: exact entries at I = L e_b, rigorous upper bound\n",
                p->inf_lo[0] / T, p->inf_hi[0] / T, p->inf_lo[1] / T, p->inf_hi[1] / T, p->inf_lo[2] / T, p->inf_hi[2] / T, mi / T);
    }
    for (int i = 0; i < p->nprimes; i++) {
        double c = -p->pv[i] * log((double)p->pr[i]) / T;
        if (c == 0) c = 0;                 /* no "-0.0000" */
        char col[3][24];
        for (int l = 0; l < 3; l++) snprintf(col[l], sizeof col[l], "%s", l == p->pl[i] ? "" : "0");
        snprintf(col[p->pl[i]], sizeof col[0], "%s", fx(c));
        char pn[24]; snprintf(pn, sizeof pn, "p=%llu", (unsigned long long)p->pr[i]);
        fprintf(o, "  %-8s %16s  %16s  %16s  %13s   min valuation %.15g of the entries of S_%d\n", pn, col[0], col[1], col[2], fx(c), p->pv[i], p->pl[i] + 1);
    }
    fprintf(o, "  %-8s %16s  %16s  %16s  %13s   h_l(z) is a p-unit entry of every probe\n", "other p", "0", "0", "0", "0");
    fprintf(o, "\n  sum over places of the local minima, divided by T:  [%s, %s]\n", fx(p->total_lo / T), fx(p->total_hi / T));
    fprintf(o, "  required by (2.1): <= -zeta H = %s   (zeta = eta/4)  ->  %s\n", fx(p->target / T),
            p->total_hi <= p->target ? "the local saving HOLDS for these probes" :
            (p->total_lo <= p->target ? "undecided within the bracket" : "the local saving FAILS at these parameters"));
    fprintf(o, "  heuristic of Section 1.6:  (R - H)/2 = %s;   paper's bounds (4.7)/(4.3): inf(S_a) <= %s, saving >= %s, total <= %s\n",
            fx((t->R - t->H) / 2), fx(p->paper_inf1 / T), fx(p->paper_fin / T), fx(p->paper_total / T));
    fprintf(o, "\n  hypotheses the paper imposes before this step (Section 4.1, 4.3):\n");
    fprintf(o, "    k >= (U0+2)/eps = %.4g                                  %s\n", p->need_k, p->hyp_k ? "holds" : "fails");
    fprintf(o, "    3 rho + 1/T <= eps (rho >= J0/T)                        %s\n", p->hyp_rho ? "holds" : "fails");
    fprintf(o, "    H >= k log 2 and eps H >= U0 log(k+1) + (k+U0+2) log 3 + 1, i.e. H >= %.4g   %s (H = %.4f)\n", p->need_H, p->hyp_hmin1 && p->hyp_hmin2 ? "holds" : "fails", t->H);
    fprintf(o, "    (and k, T, H_min large enough for Theorem 2.1: astronomically large, see `abcp params`)\n");
}

/* ---------------- tiny materialisation ---------------- */
/* truncated polynomials in f <= 32 variables, total degree <= J0 <= 3, bignum coefficients */
typedef struct { int nm; uint64_t *key; } monos;
static uint64_t mk_add(uint64_t a, uint64_t b) { return a + b; }
static int mk_deg(uint64_t k, int f) { int d = 0; for (int i = 0; i < f; i++) d += (int)((k >> (2 * i)) & 3); return d; }
static int key_cmp(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static void monos_rec(monos *m, int f, int J0, int i, int left, uint64_t key, long *cap)
{
    if (i == f) { if (m->nm >= *cap) { *cap *= 2; m->key = realloc(m->key, sizeof(uint64_t) * (size_t)*cap); } m->key[m->nm++] = key; return; }
    for (int e = 0; e <= left; e++) monos_rec(m, f, J0, i + 1, left - e, key | ((uint64_t)e << (2 * i)), cap);
}
static int mono_index(const monos *m, uint64_t key)
{
    int lo = 0, hi = m->nm - 1;
    while (lo <= hi) { int mid = (lo + hi) / 2; if (m->key[mid] == key) return mid; if (m->key[mid] < key) lo = mid + 1; else hi = mid - 1; }
    return -1;
}
static void tp_mul(bn *r, const bn *a, const bn *b, const monos *m, int f, int J0)
{
    bn *t = malloc(sizeof(bn) * (size_t)m->nm); bn prod = BN_INIT;
    for (int i = 0; i < m->nm; i++) bn_init(&t[i]);
    for (int i = 0; i < m->nm; i++) {
        if (bn_is_zero(&a[i])) continue;
        for (int j = 0; j < m->nm; j++) {
            if (bn_is_zero(&b[j])) continue;
            uint64_t k = mk_add(m->key[i], m->key[j]);
            if (mk_deg(m->key[i], f) + mk_deg(m->key[j], f) > J0) continue;
            int idx = mono_index(m, k); if (idx < 0) continue;
            bn_mul(&prod, &a[i], &b[j]); bn_add(&t[idx], &t[idx], &prod);
        }
    }
    for (int i = 0; i < m->nm; i++) { bn_swap(&r[i], &t[i]); bn_clear(&t[i]); }
    free(t); bn_clear(&prod);
}
static void tp_pow(bn *r, const bn *a, long e, const monos *m, int f, int J0)
{
    bn *base = malloc(sizeof(bn) * (size_t)m->nm), *acc = malloc(sizeof(bn) * (size_t)m->nm);
    for (int i = 0; i < m->nm; i++) { bn_init(&base[i]); bn_set(&base[i], &a[i]); bn_init(&acc[i]); bn_set_u64(&acc[i], m->key[i] == 0); }
    while (e) { if (e & 1) tp_mul(acc, acc, base, m, f, J0); e >>= 1; if (e) tp_mul(base, base, base, m, f, J0); }
    for (int i = 0; i < m->nm; i++) { bn_swap(&r[i], &acc[i]); bn_clear(&acc[i]); bn_clear(&base[i]); }
    free(base); free(acc);
}

static uint64_t rank_mod(uint64_t **A, long rows, int cols, uint64_t P)
{
    long rank = 0;
    for (int c = 0; c < cols && rank < rows; c++) {
        long piv = -1;
        for (long r = rank; r < rows; r++) if (A[r][c]) { piv = r; break; }
        if (piv < 0) continue;
        uint64_t *tmp = A[piv]; A[piv] = A[rank]; A[rank] = tmp;
        uint64_t inv = invmod(A[rank][c], P);
        for (long r = 0; r < rows; r++) {
            if (r == rank || !A[r][c]) continue;
            uint64_t fac = mulmod(A[r][c], inv, P);
            for (int k = c; k < cols; k++) A[r][k] = (A[r][k] + P - mulmod(fac, A[rank][k], P)) % P;
        }
        rank++;
    }
    return (uint64_t)rank;
}

int probe_materialize(FILE *o, const probe_run *p, const triple *t, long maxentries)
{
    int f = p->f, J0 = p->J0;
    if (p->bigmode) { fprintf(o, "  (materialisation needs bignum mode)\n"); return 0; }
    if (f > 32) { fprintf(o, "  (materialisation needs f <= 32; here f = %d)\n", f); return 0; }
    double ent = exp(p->logr + p->logd);
    if (ent > (double)maxentries) { fprintf(o, "  (materialisation skipped: r*d = %.3g entries > %ld)\n", ent, maxentries); return 0; }
    monos m = { 0, NULL }; long cap = 64; m.key = malloc(sizeof(uint64_t) * (size_t)cap);
    monos_rec(&m, f, J0, 0, J0, 0, &cap);
    qsort(m.key, (size_t)m.nm, sizeof(uint64_t), key_cmp);
    int d = m.nm;
    const uint64_t P = 4611686018427387847ULL;   /* a prime below 2^62 */
    fprintf(o, "\n== materialised probes (every entry written out) ==\n");
    int allok = 1;
    for (int l = 0; l < 3; l++) {
        /* h_l(z+u) truncated at degree J0 */
        bn *h = malloc(sizeof(bn) * (size_t)d), *g = malloc(sizeof(bn) * (size_t)d), *gp = malloc(sizeof(bn) * (size_t)d), *tmp = malloc(sizeof(bn) * (size_t)d);
        for (int i = 0; i < d; i++) { bn_init(&h[i]); bn_set_u64(&h[i], m.key[i] == 0); bn_init(&g[i]); bn_init(&gp[i]); bn_init(&tmp[i]); }
        for (int e = 1; e <= p->E; e++) {
            if (!p->bpe[e]) continue;
            for (int i = 0; i < d; i++) bn_set_u64(&g[i], 0);
            for (int j = 0; j < p->nd[l][e]; j++) {
                /* (z_lej + u_lej) (b + u_b)^j */
                for (int i = 0; i < d; i++) bn_set_u64(&tmp[i], 0);
                for (int a = 0; a <= J0 && a <= j; a++) {          /* C(j,a) b^(j-a) u_b^a */
                    bn c = BN_INIT; bn_pow(&c, &p->base, (unsigned long)(j - a));
                    long bin = 1; for (int x = 0; x < a; x++) bin = bin * (j - x) / (x + 1);
                    bn_mul_i64(&c, &c, bin);
                    int idx = mono_index(&m, (uint64_t)a); if (idx >= 0) bn_add(&tmp[idx], &tmp[idx], &c);
                    bn_clear(&c);
                }
                for (int i = 0; i < d; i++) bn_set_u64(&gp[i], 0);
                int v = p->var0[l][e] + j;
                bn_set(&gp[mono_index(&m, 0)], &p->z[v]);
                if (J0 >= 1) bn_set_u64(&gp[mono_index(&m, 1ULL << (2 * v))], 1);
                tp_mul(gp, gp, tmp, &m, f, J0);
                for (int i = 0; i < d; i++) bn_add(&g[i], &g[i], &gp[i]);
            }
            tp_pow(g, g, p->bpe[e], &m, f, J0);
            tp_mul(h, h, g, &m, f, J0);
        }
        /* rows */
        long L = p->L[l];
        double nrows_d = exp(lchoose((double)L + f, (double)f));
        long nrows = (long)(nrows_d + 0.5);
        uint64_t **A = malloc(sizeof(uint64_t *) * (size_t)nrows);
        double maxlog = -INFINITY; long *minv = malloc(sizeof(long) * (size_t)(t->x[l].f.n + 1));
        for (int i = 0; i < t->x[l].f.n; i++) minv[i] = 1L << 40;
        int *I = calloc((size_t)f, sizeof(int)); long row = 0;
        bn *q = malloc(sizeof(bn) * (size_t)d), *lin = malloc(sizeof(bn) * (size_t)d), *ent = malloc(sizeof(bn) * (size_t)d);
        for (int i = 0; i < d; i++) { bn_init(&q[i]); bn_init(&lin[i]); bn_init(&ent[i]); }
        /* enumerate I with |I| <= L in lexicographic order */
        for (;;) {
            int tot = 0; for (int i = 0; i < f; i++) tot += I[i];
            if (tot <= L) {
                for (int i = 0; i < d; i++) bn_set_u64(&q[i], m.key[i] == 0);
                for (int v = 0; v < f; v++) {
                    if (!I[v]) continue;
                    for (int i = 0; i < d; i++) bn_set_u64(&lin[i], 0);
                    bn_set(&lin[mono_index(&m, 0)], &p->z[v]);
                    if (J0 >= 1) bn_set_u64(&lin[mono_index(&m, 1ULL << (2 * v))], 1);
                    tp_pow(lin, lin, I[v], &m, f, J0);
                    tp_mul(q, q, lin, &m, f, J0);
                }
                tp_mul(ent, h, q, &m, f, J0);
                A[row] = malloc(sizeof(uint64_t) * (size_t)d);
                for (int i = 0; i < d; i++) {
                    A[row][i] = bn_mod_u64(&ent[i], P);
                    if (!bn_is_zero(&ent[i])) {
                        double lg = bn_log(&ent[i]); if (lg > maxlog) maxlog = lg;
                        for (int k = 0; k < t->x[l].f.n; k++) { long vv = bn_val(&ent[i], t->x[l].f.p[k]); if (vv < minv[k]) minv[k] = vv; }
                    }
                }
                row++;
            }
            int i = f - 1;
            while (i >= 0) { I[i]++; int s = 0; for (int k = 0; k < f; k++) s += I[k]; if (s <= L) break; I[i] = 0; i--; }
            if (i < 0) break;
        }
        uint64_t rk = rank_mod(A, row, d, P);
        double inf_err = fabs(maxlog - p->inf_lo[l]);
        int infok = J0 == 0 ? inf_err < 1e-6 : (maxlog >= p->inf_lo[l] - 1e-6 && maxlog <= p->inf_hi[l] + 1e-6);
        int vok = 1;
        for (int i = 0; i < p->nprimes; i++) if (p->pl[i] == l) for (int k = 0; k < t->x[l].f.n; k++) if (t->x[l].f.p[k] == p->pr[i] && (double)minv[k] != p->pv[i]) vok = 0;
        fprintf(o, "  S_%d: %ld x %d, rank %llu (full column rank %s), max log|entry| = %.4f (%s), min valuations at the primes of A_%d %s\n",
                l + 1, row, d, (unsigned long long)rk, (long)rk == d ? "ok" : "FAIL", maxlog, infok ? "matches the structural value" : "MISMATCH", l + 1, vok ? "match" : "MISMATCH");
        if ((long)rk != d || !infok || !vok) allok = 0;
        for (long r = 0; r < row; r++) free(A[r]);
        free(A); free(I); free(minv);
        for (int i = 0; i < d; i++) { bn_clear(&h[i]); bn_clear(&g[i]); bn_clear(&gp[i]); bn_clear(&tmp[i]); bn_clear(&q[i]); bn_clear(&lin[i]); bn_clear(&ent[i]); }
        free(h); free(g); free(gp); free(tmp); free(q); free(lin); free(ent);
    }
    fprintf(o, "  the three probes sit in disjoint row blocks by construction; materialised check: %s\n", allok ? "all agree" : "DISAGREEMENT");
    free(m.key);
    return allok ? 1 : -1;
}

/* ---------------- enumeration ---------------- */
static uint32_t *rad_sieve(uint64_t N)
{
    uint32_t *r = malloc(sizeof(uint32_t) * (size_t)(N + 1));
    if (!r) return NULL;
    for (uint64_t i = 0; i <= N; i++) r[i] = 1;
    for (uint64_t p = 2; p <= N; p++) if (r[p] == 1) for (uint64_t m = p; m <= N; m += p) r[m] *= (uint32_t)p;
    return r;
}
typedef struct { uint32_t rad, n; } rn;
static int rn_cmp(const void *a, const void *b) { const rn *x = a, *y = b; if (x->rad != y->rad) return x->rad < y->rad ? -1 : 1; return x->n < y->n ? -1 : x->n > y->n; }

long abc_search(uint64_t N, double qmin, hit *out, long cap, long *nhits_q1)
{
    if (N < 2 || N > 20000000ULL) return -1;
    uint32_t *rad = rad_sieve(N); if (!rad) return -1;
    rn *byrad = malloc(sizeof(rn) * (size_t)N);
    for (uint64_t i = 1; i <= N; i++) { byrad[i - 1].rad = rad[i]; byrad[i - 1].n = (uint32_t)i; }
    qsort(byrad, (size_t)N, sizeof(rn), rn_cmp);
    long cnt = 0, h1 = 0;
    for (uint64_t c = 2; c <= N; c++) {
        uint64_t rc = rad[c];
        if (2 * rc >= c && c > 2) continue;            /* rad(abc) >= 2 rad(c) > c for c > 2 unless a = b = 1 */
        double lim = (double)c / rc;                     /* need rad(a) rad(b) < c / rad(c) */
        for (uint64_t i = 0; i < N && byrad[i].rad < lim; i++) {
            uint64_t a = byrad[i].n;
            if (2 * a > c) continue;
            uint64_t b = c - a;
            if (gcd64(a, c) != 1) continue;
            u128 r = (u128)rad[a] * rad[b] * rc;
            if (r >= c) continue;
            h1++;
            double q = log((double)c) / log((double)r);
            if (q >= qmin) { if (cnt < cap && out) { out[cnt].a = a; out[cnt].b = b; out[cnt].c = c; out[cnt].rad = (uint64_t)r; out[cnt].q = q; } cnt++; }
        }
    }
    free(rad); free(byrad);
    if (nhits_q1) *nhits_q1 = h1;
    return cnt;
}

int least_multiplier(uint64_t X, long u, long v, hit *best, double *logK)
{
    if (X < 2 || X > 20000000ULL || u < 1 || v < 1) return 0;
    uint32_t *rad = rad_sieve(X); if (!rad) return 0;
    rn *byrad = malloc(sizeof(rn) * (size_t)X);
    for (uint64_t i = 1; i <= X; i++) { byrad[i - 1].rad = rad[i]; byrad[i - 1].n = (uint32_t)i; }
    qsort(byrad, (size_t)X, sizeof(rn), rn_cmp);
    double eps = (double)u / v;
    best->a = 1; best->b = 1; best->c = 2; best->rad = 2;
    double bestlog = log(2.0) - (1 + eps) * log(2.0);   /* log of c / rad^(1+eps) */
    bn x = BN_INIT, y = BN_INIT, t = BN_INIT;
    for (uint64_t c = 3; c <= X; c++) {
        double lc = log((double)c);
        double radlim = exp((lc - bestlog) / (1 + eps)) * (1 + 1e-9);   /* need rad(abc) < radlim */
        uint64_t rc = rad[c];
        if (2.0 * rc >= radlim) continue;
        double lim = radlim / rc;
        for (uint64_t i = 0; i < X && byrad[i].rad < lim; i++) {
            uint64_t a = byrad[i].n;
            if (2 * a > c || gcd64(a, c) != 1) continue;
            uint64_t b = c - a;
            double r = (double)rad[a] * rad[b] * rc;
            if (r >= radlim) continue;
            uint64_t R = (uint64_t)rad[a] * rad[b] * rc;
            /* exact: c^v * radbest^(u+v) > cbest^v * R^(u+v) ? */
            bn_pow_u64(&x, c, (unsigned long)v); bn_pow_u64(&t, best->rad, (unsigned long)(u + v)); bn_mul(&x, &x, &t);
            bn_pow_u64(&y, best->c, (unsigned long)v); bn_pow_u64(&t, R, (unsigned long)(u + v)); bn_mul(&y, &y, &t);
            if (bn_cmp(&x, &y) > 0) {
                best->a = a; best->b = b; best->c = c; best->rad = R;
                best->q = lc / log((double)R);
                bestlog = lc - (1 + eps) * log((double)R);
            }
        }
    }
    bn_clear(&x); bn_clear(&y); bn_clear(&t);
    free(rad); free(byrad);
    if (best->c == 2) best->q = 1;
    *logK = bestlog;
    return 1;
}
