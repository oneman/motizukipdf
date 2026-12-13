/* curves.c — see curves.h */
#include "curves.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

/* ---------------- integer polynomials ---------------- */
void zpoly_init(zpoly *f) { f->deg = -1; f->c = NULL; }
void zpoly_clear(zpoly *f)
{
    if (f->c) for (int i = 0; i <= f->deg; i++) bn_clear(&f->c[i]);
    free(f->c); f->c = NULL; f->deg = -1;
}
static void zp_alloc(zpoly *f, int deg)       /* zero polynomial with room for degree deg */
{
    zpoly_clear(f);
    f->c = calloc((size_t)(deg < 0 ? 1 : deg + 1), sizeof(bn));
    f->deg = deg;
}
static void zp_norm(zpoly *f) { while (f->deg >= 0 && bn_is_zero(&f->c[f->deg])) { bn_clear(&f->c[f->deg]); f->deg--; } }
static void zp_swap(zpoly *a, zpoly *b) { zpoly t = *a; *a = *b; *b = t; }

void zpoly_set(zpoly *r, const zpoly *a)
{
    if (r == a) return;
    zpoly t; zpoly_init(&t); zp_alloc(&t, a->deg);
    for (int i = 0; i <= a->deg; i++) bn_set(&t.c[i], &a->c[i]);
    zp_swap(r, &t); zpoly_clear(&t);
}
static void zp_addsub(zpoly *r, const zpoly *a, const zpoly *b, int sub)
{
    int d = a->deg > b->deg ? a->deg : b->deg;
    zpoly t; zpoly_init(&t); zp_alloc(&t, d);
    for (int i = 0; i <= d; i++) {
        if (i <= a->deg) bn_set(&t.c[i], &a->c[i]);
        if (i <= b->deg) { if (sub) bn_sub(&t.c[i], &t.c[i], &b->c[i]); else bn_add(&t.c[i], &t.c[i], &b->c[i]); }
    }
    zp_norm(&t); zp_swap(r, &t); zpoly_clear(&t);
}
void zpoly_add(zpoly *r, const zpoly *a, const zpoly *b) { zp_addsub(r, a, b, 0); }
void zpoly_sub(zpoly *r, const zpoly *a, const zpoly *b) { zp_addsub(r, a, b, 1); }
void zpoly_mul(zpoly *r, const zpoly *a, const zpoly *b)
{
    zpoly t; zpoly_init(&t);
    if (a->deg < 0 || b->deg < 0) { zp_swap(r, &t); zpoly_clear(&t); return; }
    zp_alloc(&t, a->deg + b->deg);
    bn m = BN_INIT;
    for (int i = 0; i <= a->deg; i++) for (int j = 0; j <= b->deg; j++) { bn_mul(&m, &a->c[i], &b->c[j]); bn_add(&t.c[i + j], &t.c[i + j], &m); }
    bn_clear(&m); zp_norm(&t); zp_swap(r, &t); zpoly_clear(&t);
}
void zpoly_deriv(zpoly *r, const zpoly *a)
{
    zpoly t; zpoly_init(&t);
    if (a->deg >= 1) { zp_alloc(&t, a->deg - 1); for (int i = 1; i <= a->deg; i++) bn_mul_i64(&t.c[i - 1], &a->c[i], i); zp_norm(&t); }
    zp_swap(r, &t); zpoly_clear(&t);
}
static void zp_content(bn *g, const zpoly *a)
{
    bn_set_i64(g, 0);
    for (int i = 0; i <= a->deg; i++) bn_gcd(g, g, &a->c[i]);
}
static void zp_primitive(zpoly *a)
{
    if (a->deg < 0) return;
    bn g = BN_INIT; zp_content(&g, a);
    if (bn_sgn(&a->c[a->deg]) < 0) bn_neg(&g, &g);
    for (int i = 0; i <= a->deg; i++) bn_divmod(&a->c[i], NULL, &a->c[i], &g);
    bn_clear(&g);
}
/* r = pseudo-remainder of a by b (b != 0), made primitive */
static void zp_prem(zpoly *r, const zpoly *a, const zpoly *b)
{
    zpoly t; zpoly_init(&t); zpoly_set(&t, a);
    bn m = BN_INIT, lb = BN_INIT; bn_set(&lb, &b->c[b->deg]);
    while (t.deg >= b->deg && t.deg >= 0) {
        bn lt = BN_INIT; bn_set(&lt, &t.c[t.deg]);
        int sh = t.deg - b->deg;
        for (int i = 0; i <= t.deg; i++) bn_mul(&t.c[i], &t.c[i], &lb);
        for (int i = 0; i <= b->deg; i++) { bn_mul(&m, &b->c[i], &lt); bn_sub(&t.c[i + sh], &t.c[i + sh], &m); }
        bn_clear(&lt);
        zp_norm(&t);
        zp_primitive(&t);
    }
    bn_clear(&m); bn_clear(&lb);
    zp_swap(r, &t); zpoly_clear(&t);
}
void zpoly_gcd(zpoly *r, const zpoly *a, const zpoly *b)
{
    zpoly x, y, z; zpoly_init(&x); zpoly_init(&y); zpoly_init(&z);
    zpoly_set(&x, a); zpoly_set(&y, b); zp_primitive(&x); zp_primitive(&y);
    if (x.deg < y.deg) zp_swap(&x, &y);
    while (y.deg >= 0) { zp_prem(&z, &x, &y); zp_swap(&x, &y); zp_swap(&y, &z); }
    zp_primitive(&x);
    zp_swap(r, &x); zpoly_clear(&x); zpoly_clear(&y); zpoly_clear(&z);
}
int zpoly_divides(const zpoly *b, const zpoly *a)
{
    if (b->deg < 0) return a->deg < 0;
    zpoly r; zpoly_init(&r); zp_prem(&r, a, b);
    int ok = r.deg < 0; zpoly_clear(&r); return ok;
}
int zpoly_rad_deg(const zpoly *a)
{
    zpoly d, g; zpoly_init(&d); zpoly_init(&g);
    zpoly_deriv(&d, a); zpoly_gcd(&g, a, &d);
    int n = a->deg - (g.deg < 0 ? 0 : g.deg);
    zpoly_clear(&d); zpoly_clear(&g); return n;
}
static void zp_const(zpoly *f, long v) { zp_alloc(f, 0); bn_set_i64(&f->c[0], v); zp_norm(f); }
static void zp_var(zpoly *f) { zp_alloc(f, 1); bn_set_i64(&f->c[1], 1); }

void zpoly_sprint(char *buf, int len, const zpoly *f)
{
    int k = 0; buf[0] = 0;
    if (f->deg < 0) { snprintf(buf, len, "0"); return; }
    for (int i = f->deg; i >= 0 && k < len - 1; i--) {
        if (bn_is_zero(&f->c[i])) continue;
        bn a = BN_INIT; bn_abs(&a, &f->c[i]);
        char cs[64]; bn_sprint(cs, sizeof cs, &a, 24);
        int one = bn_cmp_i64(&a, 1) == 0;
        const char *sg = bn_sgn(&f->c[i]) < 0 ? (k ? " - " : "-") : (k ? " + " : "");
        if (i == 0) k += snprintf(buf + k, len - k, "%s%s", sg, cs);
        else if (i == 1) k += snprintf(buf + k, len - k, "%s%st", sg, one ? "" : cs);
        else k += snprintf(buf + k, len - k, "%s%st^%d", sg, one ? "" : cs, i);
        bn_clear(&a);
    }
}

/* recursive descent: expr = term {(+|-) term}; term = factor {[*] factor}; factor = [-] primary [^ n] */
typedef struct { const char *s; int bad; char *err; int errlen; } zpp;
static void zp_ws(zpp *P) { while (*P->s == ' ') P->s++; }
static void zp_expr(zpp *P, zpoly *r);
static void zp_primary(zpp *P, zpoly *r)
{
    zp_ws(P);
    if (*P->s == '(') {
        P->s++; zp_expr(P, r); zp_ws(P);
        if (*P->s != ')') { P->bad = 1; snprintf(P->err, P->errlen, "missing ')'"); return; }
        P->s++;
    } else if (*P->s == 't' || *P->s == 'x' || *P->s == 'X') { P->s++; zp_var(r); }
    else if (isdigit((unsigned char)*P->s)) {
        char tmp[512]; int n = 0;
        while (isdigit((unsigned char)*P->s) && n < 511) tmp[n++] = *P->s++;
        tmp[n] = 0; zp_alloc(r, 0); bn_parse(&r->c[0], tmp); zp_norm(r);
    } else { P->bad = 1; snprintf(P->err, P->errlen, "unexpected '%c'", *P->s ? *P->s : '?'); }
}
static void zp_factor(zpp *P, zpoly *r)
{
    zp_ws(P);
    int neg = 0;
    if (*P->s == '-') { neg = 1; P->s++; }
    zp_primary(P, r); if (P->bad) return;
    zp_ws(P);
    if (*P->s == '^') {
        P->s++; zp_ws(P);
        char *end; long e = strtol(P->s, &end, 10);
        if (end == P->s || e < 0 || e > 400) { P->bad = 1; snprintf(P->err, P->errlen, "bad exponent"); return; }
        P->s = end;
        zpoly acc; zpoly_init(&acc); zp_const(&acc, 1);
        for (long i = 0; i < e; i++) zpoly_mul(&acc, &acc, r);
        zp_swap(r, &acc); zpoly_clear(&acc);
    }
    if (neg) { zpoly m; zpoly_init(&m); zp_const(&m, -1); zpoly_mul(r, r, &m); zpoly_clear(&m); }
}
static void zp_term(zpp *P, zpoly *r)
{
    zp_factor(P, r);
    while (!P->bad) {
        zp_ws(P);
        if (*P->s == '*') P->s++;
        else if (!(*P->s == '(' || *P->s == 't' || *P->s == 'x' || *P->s == 'X' || isdigit((unsigned char)*P->s))) break;
        zpoly g; zpoly_init(&g); zp_factor(P, &g); zpoly_mul(r, r, &g); zpoly_clear(&g);
    }
}
static void zp_expr(zpp *P, zpoly *r)
{
    zp_term(P, r);
    while (!P->bad) {
        zp_ws(P);
        char op = *P->s;
        if (op != '+' && op != '-') break;
        P->s++;
        zpoly g; zpoly_init(&g); zp_term(P, &g);
        if (op == '+') zpoly_add(r, r, &g); else zpoly_sub(r, r, &g);
        zpoly_clear(&g);
    }
}
int zpoly_parse(zpoly *f, const char *s, char *err, int errlen)
{
    zpp P = { s, 0, err, errlen };
    zp_expr(&P, f); zp_ws(&P);
    if (!P.bad && *P.s) { P.bad = 1; snprintf(err, errlen, "unexpected '%c' in '%s'", *P.s, s); }
    return !P.bad;
}

/* ---------------- Mason–Stothers ---------------- */
int mason_report(FILE *o, const char *fs, const char *gs, const char *hs)
{
    zpoly f, g, h, s, P, W, W2, d, G; zpoly_init(&f); zpoly_init(&g); zpoly_init(&h); zpoly_init(&s);
    zpoly_init(&P); zpoly_init(&W); zpoly_init(&W2); zpoly_init(&d); zpoly_init(&G);
    char err[200], b1[400];
    int ok = 1;
    if (!zpoly_parse(&f, fs, err, sizeof err) || !zpoly_parse(&g, gs, err, sizeof err) || (hs && !zpoly_parse(&h, hs, err, sizeof err))) {
        fprintf(o, "error: %s\n", err); ok = 0; goto out;
    }
    zpoly_add(&s, &f, &g);
    if (!hs) zpoly_set(&h, &s);
    fprintf(o, "Mason–Stothers (Section 1.4): f + g = h in Q[t]\n");
    zpoly_sprint(b1, sizeof b1, &f); fprintf(o, "  f = %s   (deg %d)\n", b1, f.deg);
    zpoly_sprint(b1, sizeof b1, &g); fprintf(o, "  g = %s   (deg %d)\n", b1, g.deg);
    zpoly_sprint(b1, sizeof b1, &h); fprintf(o, "  h = %s   (deg %d)\n", b1, h.deg);
    zpoly_sub(&d, &s, &h);
    if (d.deg >= 0) { fprintf(o, "  f + g != h: this is not a solution\n"); ok = 0; goto out; }
    if (f.deg < 0 || g.deg < 0 || h.deg < 0) { fprintf(o, "  all three must be nonzero\n"); ok = 0; goto out; }
    zpoly_gcd(&G, &f, &g);
    if (G.deg > 0) { zpoly_sprint(b1, sizeof b1, &G); fprintf(o, "  f and g share the factor %s: not relatively prime\n", b1); ok = 0; goto out; }
    if (f.deg <= 0 && g.deg <= 0) { fprintf(o, "  all constant: the theorem needs one nonconstant term\n"); ok = 0; goto out; }
    zpoly_mul(&P, &f, &g); zpoly_mul(&P, &P, &h);
    int n0 = zpoly_rad_deg(&P);
    int md = f.deg; if (g.deg > md) md = g.deg; if (h.deg > md) md = h.deg;
    fprintf(o, "  deg fgh = %d, distinct complex roots of fgh n0 = %d  (deg fgh - deg gcd(fgh, (fgh)'))\n", P.deg, n0);
    fprintf(o, "  max(deg f, deg g, deg h) = %d  <=  n0 - 1 = %d : %s%s\n", md, n0 - 1, md <= n0 - 1 ? "holds" : "FAILS",
            md == n0 - 1 ? "  (equality: extremal)" : "");
    if (md > n0 - 1) ok = 0;
    /* the proof: W = f'g - fg' */
    zpoly fp, gp, hp, m1; zpoly_init(&fp); zpoly_init(&gp); zpoly_init(&hp); zpoly_init(&m1);
    zpoly_deriv(&fp, &f); zpoly_deriv(&gp, &g); zpoly_deriv(&hp, &h);
    zpoly_mul(&W, &fp, &g); zpoly_mul(&m1, &f, &gp); zpoly_sub(&W, &W, &m1);
    zpoly_mul(&W2, &gp, &h); zpoly_mul(&m1, &g, &hp); zpoly_sub(&W2, &W2, &m1);
    zpoly_add(&m1, &W, &W2);
    zpoly_sprint(b1, sizeof b1, &W);
    fprintf(o, "  Wronskian W = f'g - fg' = %s   (deg %d <= deg f + deg g - 1 = %d)\n", b1, W.deg, f.deg + g.deg - 1);
    fprintf(o, "  W != 0 since f/g is nonconstant: %s;  g'h - gh' = -W (any two give W up to sign): %s\n",
            W.deg >= 0 ? "yes" : "NO", m1.deg < 0 ? "yes" : "NO");
    zpoly_deriv(&d, &P); zpoly_gcd(&G, &P, &d);
    int div = zpoly_divides(&G, &W);
    fprintf(o, "  fgh / rad(fgh) = gcd(fgh, (fgh)') has degree %d = deg fgh - n0 and divides W: %s\n", G.deg, div ? "yes" : "NO");
    fprintf(o, "  so deg fgh - n0 <= deg W <= deg f + deg g - 1, which is the inequality for deg h.\n");
    if (!div || W.deg < 0 || m1.deg >= 0) ok = 0;
    zpoly_clear(&fp); zpoly_clear(&gp); zpoly_clear(&hp); zpoly_clear(&m1);
out:
    zpoly_clear(&f); zpoly_clear(&g); zpoly_clear(&h); zpoly_clear(&s); zpoly_clear(&P);
    zpoly_clear(&W); zpoly_clear(&W2); zpoly_clear(&d); zpoly_clear(&G);
    return ok;
}

/* ---------------- binary forms, Theorem B over Q ---------------- */
void bform_clear(bform *F) { zpoly_clear(&F->f); bn_clear(&F->content); }
int bform_parse(bform *F, const char *s, int r, char *err, int errlen)
{
    memset(F, 0, sizeof *F); zpoly_init(&F->f); bn_init(&F->content);
    if (!strcmp(s, "abc")) { s = "t(t+1)"; if (r <= 0) r = 3; }
    snprintf(F->text, sizeof F->text, "%s", s);
    if (!zpoly_parse(&F->f, s, err, errlen)) return 0;
    if (F->f.deg < 0) { snprintf(err, errlen, "the form is zero"); return 0; }
    if (r <= 0) r = F->f.deg;
    if (r < F->f.deg) { snprintf(err, errlen, "degree %d is less than deg f = %d", r, F->f.deg); return 0; }
    F->r = r;
    zp_content(&F->content, &F->f);
    zp_primitive(&F->f);
    double m = 0;
    for (int i = 0; i <= F->f.deg; i++) { double l = bn_is_zero(&F->f.c[i]) ? 0 : bn_log(&F->f.c[i]); if (l > m) m = l; }
    F->hF = m;
    F->squarefree = (r - F->f.deg <= 1) && zpoly_rad_deg(&F->f) == F->f.deg;
    return 1;
}
static double log_rad_bn(const bn *v0, uint64_t *pr, int *np, int maxp, int *exact)
{
    bn v = BN_INIT; bn_abs(&v, v0);
    double N = 0; *np = 0; *exact = 1;
    for (uint32_t p = 2; p < 65536 && !bn_fits_i64(&v); p += (p == 2 ? 1 : 2)) {
        if (bn_mod_u64(&v, p)) continue;
        if (!is_prime(p)) continue;
        while (bn_mod_u64(&v, p) == 0) bn_divmod_u32(&v, &v, p);
        N += log((double)p); if (*np < maxp) pr[(*np)++] = p;
    }
    if (bn_fits_i64(&v)) {
        uint64_t u = (uint64_t)bn_get_i64(&v);
        if (u > 1) { factors f; factor(u, &f); for (int i = 0; i < f.n; i++) { N += log((double)f.p[i]); if (*np < maxp) pr[(*np)++] = f.p[i]; } }
    } else { N += bn_log(&v); *exact = 0; }          /* unfactored cofactor: counts as an upper bound */
    bn_clear(&v);
    return N;
}
int form_eval(const bform *F, long x, long y, double eta, formpt *out)
{
    memset(out, 0, sizeof *out); out->x = x; out->y = y;
    if (gcd64((uint64_t)labs(x), (uint64_t)labs(y)) != 1) return 0;
    bn v = BN_INIT, t = BN_INIT, px = BN_INIT, py = BN_INIT;
    for (int i = 0; i <= F->f.deg; i++) {
        if (bn_is_zero(&F->f.c[i])) continue;
        bn_set_i64(&px, x); bn_pow(&px, &px, (unsigned long)i);
        bn_set_i64(&py, y); bn_pow(&py, &py, (unsigned long)(F->r - i));
        bn_mul(&t, &px, &py); bn_mul(&t, &t, &F->f.c[i]); bn_add(&v, &v, &t);
    }
    int ok = !bn_is_zero(&v);
    if (ok) {
        out->hP = log((double)(labs(x) > labs(y) ? labs(x) : labs(y)));
        out->N = log_rad_bn(&v, out->primes, &out->np, 32, &out->exact);
        out->defect = (F->r - 2 - eta) * out->hP - out->N;
    }
    bn_clear(&v); bn_clear(&t); bn_clear(&px); bn_clear(&py);
    return ok;
}
int form_report(FILE *o, const char *form, int r, long x, long y, double eta, long box)
{
    bform F; char err[200], b1[400];
    if (!bform_parse(&F, form, r, err, sizeof err)) { fprintf(o, "error: %s\n", err); bform_clear(&F); return 0; }
    zpoly_sprint(b1, sizeof b1, &F.f);
    fprintf(o, "Theorem B over Q (K = Q, d = 1, delta_K = 0)\n");
    fprintf(o, "  F(X, Y) = Y^%d f(X/Y), f = %s  (made primitive)\n", F.r, b1);
    fprintf(o, "  degree r = %d, h(F) = %.6f, squarefree: %s%s\n", F.r, F.hF, F.squarefree ? "yes" : "NO",
            F.r - F.f.deg == 1 ? "  (Y divides F: one root at infinity)" : "");
    fprintf(o, "  inequality: (r - 2 - eta) h(P) <= N^(1)_Q(F, P) + C (1 + h(F)), here eta = %g\n", eta);
    fprintf(o, "  the paper proves some C = C_{d,r,eta}; it does not make it explicit (Section 14-16).\n");
    if (!F.squarefree || F.r < 3) fprintf(o, "  note: Theorem B needs a squarefree form of degree r >= 3\n");
    int ok = 1;
    if (box <= 0) {
        formpt p;
        if (!form_eval(&F, x, y, eta, &p)) { fprintf(o, "  P = (%ld : %ld) is not a primitive point off the zeros of F\n", x, y); ok = 0; }
        else {
            fprintf(o, "  P = (%ld : %ld): h(P) = %.6f, N^(1) = %.6f%s  [primes", x, y, p.hP, p.N, p.exact ? "" : " (upper bound: unfactored cofactor)");
            for (int i = 0; i < p.np && i < 16; i++) fprintf(o, " %llu", (unsigned long long)p.primes[i]);
            fprintf(o, "%s]\n", p.np > 16 ? " ..." : "");
            fprintf(o, "  (r - 2 - eta) h(P) - N^(1) = %.6f   => C (1 + h(F)) >= %.6f\n", p.defect, p.defect);
        }
    } else {
        enum { TOP = 8 };
        formpt top[TOP]; int nt = 0; long count = 0;
        for (long yy = 0; yy <= box; yy++) for (long xx = -box; xx <= box; xx++) {
            if (yy == 0 && xx != 1) continue;
            formpt p;
            if (!form_eval(&F, xx, yy, eta, &p)) continue;
            count++;
            int pos = nt;
            while (pos > 0 && top[pos - 1].defect < p.defect) pos--;
            if (pos < TOP) { int last = nt < TOP ? nt : TOP - 1; for (int i = last; i > pos; i--) top[i] = top[i - 1]; top[pos] = p; if (nt < TOP) nt++; }
        }
        fprintf(o, "  searched %ld points (x : y) with |x|, y <= %ld\n", count, box);
        fprintf(o, "  %-18s %10s %10s %12s\n", "P", "h(P)", "N^(1)", "defect");
        for (int i = 0; i < nt; i++) {
            char ps[40]; snprintf(ps, sizeof ps, "(%ld : %ld)", top[i].x, top[i].y);
            fprintf(o, "  %-18s %10.4f %10.4f %12.4f%s\n", ps, top[i].hP, top[i].N, top[i].defect, top[i].exact ? "" : "  (N upper bound)");
        }
        if (nt) fprintf(o, "  lower bound from this box: C_{1,%d,%g} (1 + h(F)) >= %.4f, i.e. C >= %.4f\n", F.r, eta, top[0].defect, top[0].defect / (1 + F.hF));
    }
    bform_clear(&F);
    return ok;
}

/* ---------------- Frey–Hellegouarch curve ---------------- */
static int frey_ap(uint64_t p, uint64_t a, uint64_t b, long *ap)   /* a_p = -sum chi(x(x-a)(x+b)) */
{
    if (p > 2000000) return 0;
    char *sq = calloc(p, 1);
    for (uint64_t x = 1; x < p; x++) sq[(x * x) % p] = 1;
    long s = 0;
    for (uint64_t x = 0; x < p; x++) {
        uint64_t v = mulmod(mulmod(x, (x + p - a) % p, p), (x + b) % p, p);
        if (v) s += sq[v] ? 1 : -1;
    }
    free(sq);
    *ap = -s;
    return 1;
}
int frey_report(FILE *o, const triple *t, int verbose)
{
    if (t->nonsum || !t->x[0].hasv || !t->x[1].hasv || !t->x[2].hasv) { fprintf(o, "frey: needs an actual triple a + b = c\n"); return 0; }
    const bn *a = &t->x[0].v, *b = &t->x[1].v;
    char sa[64], sb[64]; bn_sprint(sa, sizeof sa, a, 30); bn_sprint(sb, sizeof sb, b, 30);
    fprintf(o, "Frey–Hellegouarch curve (Section 1.4)  E: y^2 = x (x - a)(x + b),  a = %s, b = %s\n", sa, sb);
    double logD = log(16.0) + 2 * (t->x[0].logv + t->x[1].logv + t->x[2].logv);
    bn c4 = BN_INIT, m = BN_INIT;
    bn_mul(&c4, a, a); bn_mul(&m, a, b); bn_add(&c4, &c4, &m); bn_mul(&m, b, b); bn_add(&c4, &c4, &m); bn_mul_i64(&c4, &c4, 16);
    int v2 = bn_val(&c4, 2);
    char s4[64]; bn_sprint(s4, sizeof s4, &c4, 30);
    fprintf(o, "  Delta = 16 (abc)^2, log Delta = %.6f\n", logD);
    fprintf(o, "  c4 = 16 (a^2 + ab + b^2) = %s, v_2(c4) = %d %s\n", s4, v2, v2 == 4 ? "(= 4, as the paper states)" : "(paper says 4)");
    double Nodd = 0; int nodd = 0;
    for (int l = 0; l < 3; l++) for (int i = 0; i < t->x[l].f.n; i++) if (t->x[l].f.p[i] != 2) { Nodd += log((double)t->x[l].f.p[i]); nodd++; }
    fprintf(o, "  odd conductor part = product of the %d odd primes of abc, log = %.6f\n", nodd, Nodd);
    fprintf(o, "  at 2: a minimal model divides Delta by at most 2^12; the conductor exponent f_2 is in [0, 8]\n");
    double slo = (logD - 12 * log(2.0)) / (Nodd + 8 * log(2.0)), shi = logD / (Nodd > 0 ? Nodd : 1e-300);
    fprintf(o, "  Szpiro ratio log|Delta_min| / log N in [%.4f, %.4f]\n", slo, shi);
    /* reduction at odd primes of abc: two of the roots 0, a, -b coincide mod p */
    int shown = 0, okall = 1;
    fprintf(o, "  odd p | abc: roots 0, a, -b of the cubic; exactly two coincide mod p (a node), so a_p = +-1\n");
    for (int l = 0; l < 3; l++) for (int i = 0; i < t->x[l].f.n; i++) {
        uint64_t p = t->x[l].f.p[i];
        if (p == 2 || p > 2000000) continue;
        uint64_t ap_ = bn_mod_u64(a, p), bp_ = bn_mod_u64(b, p);
        int c01 = ap_ == 0, c02 = bp_ == 0, c12 = (ap_ + bp_) % p == 0;
        long ap;
        frey_ap(p, ap_, bp_, &ap);
        int good = (c01 + c02 + c12 == 1) && (ap == 1 || ap == -1);
        if (!good) okall = 0;
        if (verbose || shown < 8) {
            fprintf(o, "    p = %-8llu  coincide: %s  a_p = %+ld  %s\n", (unsigned long long)p,
                    c01 ? "0 = a" : c02 ? "0 = -b" : c12 ? "a = -b" : "none", ap, ap == 1 ? "(split)" : ap == -1 ? "(nonsplit)" : "?");
            shown++;
        }
    }
    uint64_t gp[3]; int ng = 0;
    for (uint64_t p = 3; ng < 3 && p < 1000; p += 2) {
        if (!is_prime(p) || bn_mod_u64(a, p) == 0 || bn_mod_u64(b, p) == 0 || (bn_mod_u64(a, p) + bn_mod_u64(b, p)) % p == 0) continue;
        gp[ng++] = p;
    }
    fprintf(o, "  good primes (Hasse |a_p| <= 2 sqrt p):");
    for (int i = 0; i < ng; i++) { long ap; frey_ap(gp[i], bn_mod_u64(a, gp[i]), bn_mod_u64(b, gp[i]), &ap); fprintf(o, "  a_%llu = %+ld", (unsigned long long)gp[i], ap); if (fabs((double)ap) > 2 * sqrt((double)gp[i])) okall = 0; }
    fprintf(o, "\n  checks: %s\n", okall && v2 == 4 ? "all hold" : "SOME FAIL");
    bn_clear(&c4); bn_clear(&m);
    return okall && v2 == 4;
}

/* ---------------- 1 + (3^m - 1) = 3^m ---------------- */
void family_report(FILE *o, int jmax)
{
    fprintf(o, "The family 1 + (3^m - 1) = 3^m, m = 2^j: why the exponent needs 1 + eps\n");
    fprintf(o, "  for j >= 1, 2^(j+2) exactly divides 3^(2^j) - 1, so rad(abc) <= 3 (3^m - 1) / 2^(j+1) and c / rad(abc) > 2^(j+1) / 3\n");
    fprintf(o, "  %3s %8s %6s %14s %12s %10s\n", "j", "m", "v2(b)", "log c", "log rad", "q");
    for (int j = 0; j <= jmax; j++) {
        unsigned long mm = 1UL << j;
        bn c = BN_INIT, b = BN_INIT; bn_pow_u64(&c, 3, mm); bn_add_i64(&b, &c, -1);
        int v2 = bn_val(&b, 2);
        double lc = bn_log(&c), lr; int exact = 0;
        if (bn_fits_i64(&b)) { lr = log(3.0) + log((double)radical64((uint64_t)bn_get_i64(&b))); exact = 1; }
        else lr = log(3.0) + bn_log(&b) - (j + 1) * log(2.0);
        fprintf(o, "  %3d %8lu %6d %14.4f %12.4f %10.6f%s\n", j, mm, v2, lc, lr, lc / lr, exact ? "" : "  (rad bounded above, q bounded below)");
        bn_clear(&c); bn_clear(&b);
    }
    fprintf(o, "  log c - log rad >= (j+1) log 2 - log 3 grows without bound, so c <= K rad(abc) fails for every K.\n");
}

/* ---------------- Belyi maps by monodromy ---------------- */
#define PMAX 512
static int perm_parse(const char *s, int *p, int *n, char *err, int errlen)
{
    for (int i = 0; i <= PMAX; i++) p[i] = i;
    int maxv = 0;
    const char *q = s;
    while (*q) {
        while (*q == ' ') q++;
        if (!*q) break;
        if (*q != '(') { snprintf(err, errlen, "expected '(' in '%s'", s); return 0; }
        q++;
        int cyc[PMAX], k = 0;
        for (;;) {
            while (*q == ' ' || *q == ',') q++;
            if (*q == ')') { q++; break; }
            char *end; long v = strtol(q, &end, 10);
            if (end == q || v < 1 || v > PMAX - 1 || k >= PMAX) { snprintf(err, errlen, "bad cycle in '%s'", s); return 0; }
            cyc[k++] = (int)v; if (v > maxv) maxv = (int)v; q = end;
        }
        for (int i = 0; i < k; i++) {
            if (p[cyc[i]] != cyc[i]) { snprintf(err, errlen, "cycles must be disjoint in '%s'", s); return 0; }
        }
        for (int i = 0; i < k; i++) p[cyc[i]] = cyc[(i + 1) % k];
    }
    if (maxv > *n) *n = maxv;
    return 1;
}
static int perm_cycles(const int *p, int n, char *type, int tlen)
{
    int seen[PMAX] = {0}, c = 0, lens[PMAX], nl = 0;
    for (int i = 1; i <= n; i++) {
        if (seen[i]) continue;
        int l = 0, j = i; while (!seen[j]) { seen[j] = 1; j = p[j]; l++; }
        lens[nl++] = l; c++;
    }
    int k = 0; type[0] = 0;
    for (int i = 0; i < nl && k < tlen - 8; i++) k += snprintf(type + k, tlen - k, "%s%d", i ? "," : "", lens[i]);
    return c;
}
int belyi_report(FILE *o, const char *s0, const char *s1, int n)
{
    int p0[PMAX + 1], p1[PMAX + 1], pinf[PMAX + 1], comp[PMAX + 1];
    char err[200];
    if (!perm_parse(s0, p0, &n, err, sizeof err) || !perm_parse(s1, p1, &n, err, sizeof err)) { fprintf(o, "error: %s\n", err); return 0; }
    for (int i = 1; i <= n; i++) comp[i] = p1[p0[i]];             /* apply s0 then s1 */
    for (int i = 1; i <= n; i++) pinf[comp[i]] = i;               /* soo = (s0 s1)^-1 */
    int seen[PMAX + 1] = {0}, st[PMAX + 1], sp = 0, reach = 0;
    seen[1] = 1; st[sp++] = 1;
    while (sp) { int v = st[--sp]; reach++; int nb[2] = { p0[v], p1[v] }; for (int k = 0; k < 2; k++) if (!seen[nb[k]]) { seen[nb[k]] = 1; st[sp++] = nb[k]; } }
    char t0[256], t1[256], ti[256];
    int c0 = perm_cycles(p0, n, t0, sizeof t0), c1 = perm_cycles(p1, n, t1, sizeof t1), ci = perm_cycles(pinf, n, ti, sizeof ti);
    int ram = (n - c0) + (n - c1) + (n - ci);
    fprintf(o, "Belyi map of degree n = %d branched over 0, 1, oo (Section 1, Elkies)\n", n);
    fprintf(o, "  s0 cycle type [%s], s1 [%s], soo = (s0 s1)^-1 [%s]\n", t0, t1, ti);
    fprintf(o, "  transitive: %s\n", reach == n ? "yes (connected cover)" : "NO (cover is disconnected)");
    if (reach != n || ram % 2) { fprintf(o, "  not a connected cover; no genus\n"); return 0; }
    int twog2 = -2 * n + ram;           /* 2g - 2 */
    int g = (twog2 + 2) / 2;
    int pts = c0 + c1 + ci;
    fprintf(o, "  Riemann–Hurwitz: 2g - 2 = -2n + sum (e - 1) = %d + %d, so g = %d\n", -2 * n, ram, g);
    fprintf(o, "  points above {0, 1, oo}: %d + %d + %d = %d = n - (2g - 2) = %d : %s\n", c0, c1, ci, pts, n - twog2, pts == n - twog2 ? "yes" : "NO");
    if (g >= 2) fprintf(o, "  g >= 2: (1 + eps)(n - 2g + 2) < n for every eps < (2g - 2)/(n - 2g + 2) = %.6f, which Elkies uses for Mordell\n",
                        (double)twog2 / (n - twog2));
    else fprintf(o, "  g = %d < 2: no room, (n - 2g + 2) >= n\n", g);
    fprintf(o, "  with D = these %d points, 2g - 2 + #D = %d = n: the coefficient 3 - 2 = 1 of XY(X + Y) on the line, pulled back by degree n\n", pts, twog2 + pts);
    return pts == n - twog2;
}
void rh17_report(FILE *o, int N, int g, int nD, int r)
{
    if (g < 0) g = (N - 1) * (N - 2) / 2;
    if (r <= 0) r = (2 * g - 2 + 2 * N) + nD;         /* generic projection: simple branch points, D in general position */
    long T = (long)N * r - (2L * g - 2 + 2L * N);
    long U = T - nD;
    fprintf(o, "(17.1) for pi = [X : Y] of degree N = %d, genus g = %d, #D = %d, r = #B = %d\n", N, g, nD, r);
    fprintf(o, "  #T = N r - (2g - 2 + 2N) = %ld, #U = #T - #D = %ld\n", T, U);
    fprintf(o, "  (r - 2) - #U/N = %.6f, (2g - 2 + #D)/N = %.6f : %s\n", (r - 2) - (double)U / N, (2.0 * g - 2 + nD) / N,
            (long)N * (r - 2) - U == 2L * g - 2 + nD ? "equal (exactly, times N)" : "DIFFER");
    fprintf(o, "  the Theorem B coefficient r - 2 on the line, less #U/N for the unmarked contacts, is Theorem C's coefficient\n");
}
