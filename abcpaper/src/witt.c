/* witt.c — see witt.h */
#include "witt.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>

int witt_ok(uint64_t p, int s)
{
    if (s < 1 || s > W_MAXS || !is_prime(p)) return 0;
    long double v = 1; for (int i = 0; i <= s; i++) v *= p;
    return v < 4.0e18L;
}
uint64_t witt_teich(uint64_t a, uint64_t p, int s) { uint64_t m = ipow64(p, s); return powmod(a % p, ipow64(p, s - 1), m); }
/* In W(F_p) Frobenius is the identity, so V^i[a] = p^i [a] and x = sum_i p^i [x_i]. */
void witt_int_to_slots(uint64_t n, uint64_t p, int s, uint64_t *slots)
{
    uint64_t m = ipow64(p, s); n %= m;
    for (int i = 0; i < s; i++) {
        uint64_t mi = ipow64(p, s - i);
        slots[i] = n % p;
        uint64_t t = witt_teich(slots[i], p, s - i);
        n = ((n + mi - t) % mi) / p;
    }
}
uint64_t witt_slots_to_int(const uint64_t *slots, uint64_t p, int s)
{
    uint64_t m = ipow64(p, s), r = 0;
    for (int i = 0; i < s; i++) r = (r + mulmod(ipow64(p, i), witt_teich(slots[i], p, s), m)) % m;
    return r;
}
uint64_t witt_ghost(const uint64_t *slots, uint64_t p, int j)
{
    uint64_t m = ipow64(p, j + 1), g = 0;
    for (int i = 0; i <= j; i++) g = (g + mulmod(ipow64(p, i) % m, powmod(slots[i], ipow64(p, j - i), m), m)) % m;
    return g;
}

/* ---------------- polynomials in slot variables ---------------- */
#define EB 5
#define EMASK 31ULL
static int kexp(uint64_t k, int v) { return (int)((k >> (EB * v)) & EMASK); }

void wpoly_init(wpoly *f, int nv, uint64_t p, uint64_t mod, const int *slot, long D)
{
    memset(f, 0, sizeof *f);
    f->nv = nv; f->p = p; f->mod = mod; f->D = D;
    for (int v = 0; v < nv; v++) f->slot[v] = slot ? slot[v] : 0;
}
void wpoly_clear(wpoly *f) { free(f->t); f->t = NULL; f->n = f->cap = 0; }
static void push(wpoly *f, uint64_t key, uint64_t c)
{
    if (f->n == f->cap) { f->cap = f->cap ? 2 * f->cap : 8; f->t = realloc(f->t, sizeof(wterm) * (size_t)f->cap); }
    f->t[f->n].key = key; f->t[f->n].c = c; f->n++;
}
void wpoly_copy(wpoly *r, const wpoly *a)
{
    if (r == a) return;
    wterm *t = r->t; int cap = r->cap;
    *r = *a; r->t = t; r->cap = cap; r->n = 0;
    for (int i = 0; i < a->n; i++) push(r, a->t[i].key, a->t[i].c);
}
long wpoly_weight(const wpoly *f, uint64_t key) { long w = 0; for (int v = 0; v < f->nv; v++) w += kexp(key, v) * (long)ipow64(f->p, f->slot[v]); return w; }
long wpoly_energy(const wpoly *f, uint64_t key) { long w = 0; for (int v = 0; v < f->nv; v++) w += kexp(key, v) * (long)f->slot[v] * (long)ipow64(f->p, f->slot[v]); return w; }
void wpoly_set_const(wpoly *f, uint64_t c) { f->n = 0; c %= f->mod; if (c) push(f, 0, c); }
void wpoly_set_var(wpoly *f, int v, uint64_t c) { f->n = 0; c %= f->mod; if (c && (f->D < 0 || wpoly_weight(f, 1ULL << (EB * v)) <= f->D)) push(f, 1ULL << (EB * v), c); }

static int tcmp(const void *a, const void *b) { uint64_t x = ((const wterm *)a)->key, y = ((const wterm *)b)->key; return x < y ? -1 : x > y; }
static void normalize(wpoly *f)
{
    qsort(f->t, (size_t)f->n, sizeof(wterm), tcmp);
    int k = 0;
    for (int i = 0; i < f->n; i++) {
        if (k && f->t[k - 1].key == f->t[i].key) f->t[k - 1].c = (f->t[k - 1].c + f->t[i].c) % f->mod;
        else f->t[k++] = f->t[i];
    }
    int m = 0;
    for (int i = 0; i < k; i++) if (f->t[i].c) f->t[m++] = f->t[i];
    f->n = m;
}
void wpoly_add(wpoly *r, const wpoly *a, const wpoly *b)
{
    wpoly t; wpoly_init(&t, a->nv, a->p, a->mod, a->slot, a->D);
    for (int i = 0; i < a->n; i++) push(&t, a->t[i].key, a->t[i].c);
    for (int i = 0; i < b->n; i++) push(&t, b->t[i].key, b->t[i].c);
    normalize(&t); wpoly_clear(r); *r = t;
}
void wpoly_scale(wpoly *r, const wpoly *a, uint64_t c)
{
    wpoly t; wpoly_init(&t, a->nv, a->p, a->mod, a->slot, a->D);
    for (int i = 0; i < a->n; i++) push(&t, a->t[i].key, mulmod(a->t[i].c, c % a->mod, a->mod));
    normalize(&t); wpoly_clear(r); *r = t;
}
void wpoly_sub(wpoly *r, const wpoly *a, const wpoly *b) { wpoly t; wpoly_init(&t, b->nv, b->p, b->mod, b->slot, b->D); wpoly_scale(&t, b, b->mod - 1); wpoly_add(r, a, &t); wpoly_clear(&t); }
void wpoly_mul(wpoly *r, const wpoly *a, const wpoly *b)
{
    wpoly t; wpoly_init(&t, a->nv, a->p, a->mod, a->slot, a->D);
    for (int i = 0; i < a->n; i++) {
        long wa = a->D >= 0 ? wpoly_weight(a, a->t[i].key) : 0;
        for (int j = 0; j < b->n; j++) {
            uint64_t k = a->t[i].key + b->t[j].key;
            int over = 0;
            for (int v = 0; v < a->nv; v++) if (kexp(a->t[i].key, v) + kexp(b->t[j].key, v) > (int)EMASK) over = 1;
            if (over) { fprintf(stderr, "abcp: exponent overflow in a Witt polynomial (raise the truncation or lower p, s)\n"); exit(4); }
            if (a->D >= 0 && wa + wpoly_weight(b, b->t[j].key) > a->D) continue;
            push(&t, k, mulmod(a->t[i].c, b->t[j].c, a->mod));
        }
        if (t.n > 4 * 65536) normalize(&t);
    }
    normalize(&t); wpoly_clear(r); *r = t;
}
void wpoly_pow(wpoly *r, const wpoly *a, uint64_t e)
{
    wpoly base, acc; wpoly_init(&base, a->nv, a->p, a->mod, a->slot, a->D); wpoly_init(&acc, a->nv, a->p, a->mod, a->slot, a->D);
    wpoly_copy(&base, a); wpoly_set_const(&acc, 1);
    while (e) { if (e & 1) wpoly_mul(&acc, &acc, &base); e >>= 1; if (e) wpoly_mul(&base, &base, &base); }
    wpoly_clear(&base); wpoly_clear(r); *r = acc;
}
long wpoly_index(const wpoly *f) { long m = -1; for (int i = 0; i < f->n; i++) { long w = wpoly_weight(f, f->t[i].key); if (m < 0 || w < m) m = w; } return m; }
int wpoly_equal(const wpoly *a, const wpoly *b)
{
    if (a->n != b->n) return 0;
    for (int i = 0; i < a->n; i++) if (a->t[i].key != b->t[i].key || a->t[i].c != b->t[i].c) return 0;
    return 1;
}
void wpoly_print(FILE *o, const wpoly *f, const char **names, int maxterms)
{
    if (!f->n) { fprintf(o, "0"); return; }
    for (int i = 0; i < f->n && i < maxterms; i++) {
        uint64_t c = f->t[i].c; int neg = 0;
        if (c > f->mod / 2) { c = f->mod - c; neg = 1; }
        fprintf(o, "%s", i ? (neg ? " - " : " + ") : (neg ? "-" : ""));
        int any = 0;
        if (c != 1 || f->t[i].key == 0) { fprintf(o, "%llu", (unsigned long long)c); any = 1; }
        for (int v = 0; v < f->nv; v++) {
            int e = kexp(f->t[i].key, v);
            if (!e) continue;
            fprintf(o, "%s%s", any ? "·" : "", names[v]); any = 1;
            if (e > 1) fprintf(o, "^%d", e);
        }
    }
    if (f->n > maxterms) fprintf(o, " + … (%d terms)", f->n);
}

void wvec_init(wvec *v, int s, int nv, uint64_t p, const int *slot, long D)
{
    v->s = s;
    for (int j = 0; j < s; j++) wpoly_init(&v->x[j], nv, p, ipow64(p, s), slot, D);
}
void wvec_clear(wvec *v) { for (int j = 0; j < v->s; j++) wpoly_clear(&v->x[j]); }

/* ghost component w_j of a vector of polys, mod p^(j+1) (inputs: lifts) */
static void ghost_poly(wpoly *g, const wvec *a, int j)
{
    uint64_t p = a->x[0].p, m = ipow64(p, j + 1);
    wpoly acc, t; wpoly_init(&acc, a->x[0].nv, p, m, a->x[0].slot, a->x[0].D); wpoly_init(&t, a->x[0].nv, p, m, a->x[0].slot, a->x[0].D);
    for (int i = 0; i <= j; i++) {
        wpoly xi; wpoly_init(&xi, a->x[0].nv, p, m, a->x[0].slot, a->x[0].D);
        for (int k = 0; k < a->x[i].n; k++) push(&xi, a->x[i].t[k].key, a->x[i].t[k].c % m);
        wpoly_pow(&t, &xi, ipow64(p, j - i));
        wpoly_scale(&t, &t, ipow64(p, i));
        wpoly_add(&acc, &acc, &t);
        wpoly_clear(&xi);
    }
    wpoly_clear(&t); wpoly_clear(g); *g = acc;
}
/* given C_j mod p^(j+1), recover slots reduced mod p */
static int from_ghosts(wvec *r, wpoly *C, int s)
{
    uint64_t p = C[0].p;
    for (int j = 0; j < s; j++) {
        uint64_t m = ipow64(p, j + 1);
        wpoly acc; wpoly_init(&acc, C[0].nv, p, m, C[0].slot, C[0].D); wpoly_copy(&acc, &C[j]); acc.mod = m;
        for (int i = 0; i < j; i++) {
            wpoly fi, t; wpoly_init(&fi, C[0].nv, p, m, C[0].slot, C[0].D); wpoly_init(&t, C[0].nv, p, m, C[0].slot, C[0].D);
            for (int k = 0; k < r->x[i].n; k++) push(&fi, r->x[i].t[k].key, r->x[i].t[k].c);
            wpoly_pow(&t, &fi, ipow64(p, j - i)); wpoly_scale(&t, &t, ipow64(p, i));
            wpoly_sub(&acc, &acc, &t);
            wpoly_clear(&fi); wpoly_clear(&t);
        }
        uint64_t pj = ipow64(p, j);
        wpoly out; wpoly_init(&out, C[0].nv, p, ipow64(p, r->s), C[0].slot, C[0].D);
        for (int k = 0; k < acc.n; k++) {
            if (acc.t[k].c % pj) { wpoly_clear(&acc); wpoly_clear(&out); return 0; }   /* integrality failed */
            uint64_t c = (acc.t[k].c / pj) % p;
            if (c) push(&out, acc.t[k].key, c);
        }
        wpoly_clear(&acc); wpoly_clear(&r->x[j]); r->x[j] = out;
    }
    return 1;
}
static int wvec_op(wvec *r, const wvec *a, const wvec *b, int mul)
{
    int s = a->s; wpoly C[W_MAXS], ga, gb;
    for (int j = 0; j < s; j++) {
        uint64_t m = ipow64(a->x[0].p, j + 1);
        wpoly_init(&ga, a->x[0].nv, a->x[0].p, m, a->x[0].slot, a->x[0].D); wpoly_init(&gb, a->x[0].nv, a->x[0].p, m, a->x[0].slot, a->x[0].D);
        wpoly_init(&C[j], a->x[0].nv, a->x[0].p, m, a->x[0].slot, a->x[0].D);
        ghost_poly(&ga, a, j); ghost_poly(&gb, b, j);
        if (mul) wpoly_mul(&C[j], &ga, &gb); else wpoly_add(&C[j], &ga, &gb);
        wpoly_clear(&ga); wpoly_clear(&gb);
    }
    wvec out; wvec_init(&out, s, a->x[0].nv, a->x[0].p, a->x[0].slot, a->x[0].D);
    int ok = from_ghosts(&out, C, s);
    for (int j = 0; j < s; j++) wpoly_clear(&C[j]);
    wvec_clear(r); *r = out;
    return ok;
}
int wvec_add(wvec *r, const wvec *a, const wvec *b) { return wvec_op(r, a, b, 0); }
int wvec_mul(wvec *r, const wvec *a, const wvec *b) { return wvec_op(r, a, b, 1); }

/* ---------------- report and checks ---------------- */
static const char *DN[] = { "Δ0", "Δ1", "Δ2", "Δ3", "Δ4", "Δ5" };


int witt_report(FILE *o, uint64_t p, int s, uint64_t z, long D, int verbose)
{
    if (!witt_ok(p, s)) { fprintf(o, "need p prime, 1 <= s <= %d and p^(s+1) < 4e18\n", W_MAXS); return 1; }
    uint64_t m = ipow64(p, s), sl[W_MAXS];
    fprintf(o, "== Section 2.1  Witt vectors W_%d(F_%llu), P = p^(s-1) = %llu ==\n", s, (unsigned long long)p, (unsigned long long)ipow64(p, s - 1));
    witt_int_to_slots(z, p, s, sl);
    fprintf(o, "  integer map: %llu mod %llu  ->  slots (", (unsigned long long)(z % m), (unsigned long long)m);
    for (int i = 0; i < s; i++) fprintf(o, "%s%llu", i ? ", " : "", (unsigned long long)sl[i]);
    fprintf(o, ")   [x = sum_i V^i[x_i] = sum_i p^i [x_i], since Frobenius is the identity on W(F_p)]\n");
    fprintf(o, "  ghost components w_j(x) = sum_{i<=j} p^i x_i^(p^(j-i)) mod p^(j+1):");
    for (int j = 0; j < s; j++) fprintf(o, " w_%d = %llu", j, (unsigned long long)witt_ghost(sl, p, j));
    fprintf(o, "  (each = %llu mod p^(j+1))\n", (unsigned long long)(z % m));

    /* the jet of the identity: slots of z + Delta through weight D */
    int slot[W_MAXV]; for (int j = 0; j < s; j++) slot[j] = j;
    wvec Z, Dl, S; wvec_init(&Z, s, s, p, slot, D); wvec_init(&Dl, s, s, p, slot, D); wvec_init(&S, s, s, p, slot, D);
    for (int j = 0; j < s; j++) { wpoly_set_const(&Z.x[j], sl[j]); wpoly_set_var(&Dl.x[j], j, 1); }
    wvec_add(&S, &Z, &Dl);
    if (D < 0) fprintf(o, "\n  Witt jet of z + Δ, untruncated (slot j of Δ has weight p^j, energy j p^j; --D d keeps weight <= d):\n");
    else fprintf(o, "\n  Witt jet of z + Δ through weight D = %ld (slot j of Δ has weight p^j, energy j p^j):\n", D);
    for (int j = 0; j < s; j++) { fprintf(o, "    (z+Δ)_%d = ", j); wpoly_print(o, &S.x[j], DN, verbose ? 60 : 12); fprintf(o, "\n"); }
    if (s >= 2) {
        /* the formula of Section 2.1: (z+Δ)_1 = z1 + Δ1 - sum_{a=1}^{p-1} (C(p,a)/p) z0^(p-a) Δ0^a */
        wpoly f; wpoly_init(&f, s, p, m, slot, D);
        wpoly t; wpoly_init(&t, s, p, m, slot, D);
        wpoly_set_const(&f, sl[1]); wpoly_set_var(&t, 1, 1); wpoly_add(&f, &f, &t);
        for (uint64_t a = 1; a < p; a++) {
            uint64_t bin = 1; for (uint64_t x = 0; x < a; x++) bin = bin * (p - x) / (x + 1);   /* p small */
            uint64_t c = (bin / p) % p * powmod(sl[0], p - a, p) % p;
            wpoly d; wpoly_init(&d, s, p, m, slot, D); wpoly_set_var(&d, 0, 1); wpoly_pow(&d, &d, a); wpoly_scale(&d, &d, (p - c) % p);
            wpoly_add(&f, &f, &d); wpoly_clear(&d);
        }
        wpoly red; wpoly_init(&red, s, p, m, slot, D);
        for (int k = 0; k < f.n; k++) if (f.t[k].c % p) push(&red, f.t[k].key, f.t[k].c % p);
        normalize(&red);
        fprintf(o, "  check of the paper's formula for slot 1, (z+Δ)_1 = z1 + Δ1 - sum_a (C(p,a)/p) z0^(p-a) Δ0^a : %s\n", wpoly_equal(&red, &S.x[1]) ? "ok" : "MISMATCH");
        {
            wpoly q, cst; wpoly_init(&q, s, p, m, slot, D); wpoly_init(&cst, s, p, m, slot, D);
            wpoly_set_const(&cst, sl[1]); wpoly_sub(&q, &S.x[1], &cst);
            for (int k = 0; k < q.n; k++) q.t[k].c %= p;
            normalize(&q);
            fprintf(o, "  even slot 1 (weight p) has a term of weight one in the increment, as the paper notes: index of (z+Δ)_1 - z1 is %ld\n", wpoly_index(&q));
            wpoly_clear(&q); wpoly_clear(&cst);
        }
        wpoly_clear(&f); wpoly_clear(&t); wpoly_clear(&red);
    }
    /* a scalar polynomial g = X_0 X_1 + X_{s-1}^2 of the slots, and its jet at z */
    {
        wpoly g, t; wpoly_init(&g, s, p, p, slot, D); wpoly_init(&t, s, p, p, slot, D);
        wpoly a0, a1, al; wpoly_init(&a0, s, p, p, slot, D); wpoly_init(&a1, s, p, p, slot, D); wpoly_init(&al, s, p, p, slot, D);
        wpoly_copy(&a0, &S.x[0]); a0.mod = p; wpoly_copy(&a1, &S.x[s > 1 ? 1 : 0]); a1.mod = p; wpoly_copy(&al, &S.x[s - 1]); al.mod = p;
        wpoly_mul(&g, &a0, &a1); wpoly_mul(&t, &al, &al); wpoly_add(&g, &g, &t);
        fprintf(o, "\n  jet at z of the scalar polynomial g = X0·X1 + X%d^2 (evaluate at z + Δ, %s%.0ld, coefficients in F_p):\n    ", s - 1, D < 0 ? "untruncated" : "keep weight <= ", D < 0 ? 0L : D);
        wpoly_print(o, &g, DN, verbose ? 60 : 14);
        wpoly cst; wpoly_init(&cst, s, p, p, slot, D);
        for (int k = 0; k < g.n; k++) if (g.t[k].key == 0) { wpoly_set_const(&cst, g.t[k].c); }
        wpoly_sub(&t, &g, &cst);
        fprintf(o, "\n    value g(z) = %llu,  index ind_z(g - g(z)) = %ld\n", cst.n ? (unsigned long long)cst.t[0].c : 0ULL, wpoly_index(&t));
        wpoly_clear(&g); wpoly_clear(&t); wpoly_clear(&a0); wpoly_clear(&a1); wpoly_clear(&al); wpoly_clear(&cst);
    }
    wvec_clear(&Z); wvec_clear(&Dl); wvec_clear(&S);
    return 0;
}

/* symbolic checks; returns number of failures */
int witt_selftest(FILE *o, int quiet)
{
    int fails = 0;
    static const uint64_t PS[][2] = { { 2, 2 }, { 2, 3 }, { 2, 4 }, { 3, 2 }, { 3, 3 }, { 5, 2 }, { 7, 2 } };
    for (unsigned c = 0; c < sizeof PS / sizeof PS[0]; c++) {
        uint64_t p = PS[c][0]; int s = (int)PS[c][1]; uint64_t m = ipow64(p, s);
        /* 1. the integer map is a bijective ring map Z/p^s -> W_s(F_p): check against the ghost recursion on numbers */
        int okmap = 1;
        for (uint64_t x = 0; x < m && okmap; x++) {
            uint64_t sx[W_MAXS]; witt_int_to_slots(x, p, s, sx);
            if (witt_slots_to_int(sx, p, s) != x) okmap = 0;
            for (int j = 0; j < s; j++) if (witt_ghost(sx, p, j) != x % ipow64(p, j + 1)) okmap = 0;
        }
        /* 2. symbolic sum and product of X, Y: slot j of X+Y homogeneous of weight p^j with energy <= j p^j;
              slot j of XY bihomogeneous of weight p^j in each factor (Section 2.3) */
        int slot[W_MAXV]; for (int j = 0; j < s; j++) { slot[j] = j; slot[s + j] = j; }
        wvec X, Y, S, P; wvec_init(&X, s, 2 * s, p, slot, -1); wvec_init(&Y, s, 2 * s, p, slot, -1); wvec_init(&S, s, 2 * s, p, slot, -1); wvec_init(&P, s, 2 * s, p, slot, -1);
        for (int j = 0; j < s; j++) { wpoly_set_var(&X.x[j], j, 1); wpoly_set_var(&Y.x[j], s + j, 1); }
        int okint = wvec_add(&S, &X, &Y) && wvec_mul(&P, &X, &Y);
        int okhom = 1;
        for (int j = 0; j < s && okint; j++) {
            long pj = (long)ipow64(p, j);
            for (int k = 0; k < S.x[j].n; k++) { uint64_t key = S.x[j].t[k].key; if (wpoly_weight(&S.x[j], key) != pj || wpoly_energy(&S.x[j], key) > j * pj) okhom = 0; }
            for (int k = 0; k < P.x[j].n; k++) {
                uint64_t key = P.x[j].t[k].key; long wx = 0, wy = 0;
                for (int v = 0; v < s; v++) { wx += kexp(key, v) * (long)ipow64(p, v); wy += kexp(key, s + v) * (long)ipow64(p, v); }
                if (wx != pj || wy != pj) okhom = 0;
            }
        }
        /* 3. numeric agreement: substituting numbers into the symbolic laws gives addition/multiplication mod p^s */
        int oknum = 1; uint64_t seed = 12345 + c;
        for (int it = 0; it < 30 && okint; it++) {
            uint64_t x = rng_below(&seed, m), y = rng_below(&seed, m), sx[W_MAXS], sy[W_MAXS], ss[W_MAXS], sp[W_MAXS];
            witt_int_to_slots(x, p, s, sx); witt_int_to_slots(y, p, s, sy);
            witt_int_to_slots((x + y) % m, p, s, ss); witt_int_to_slots(mulmod(x, y, m), p, s, sp);
            for (int j = 0; j < s; j++) {
                uint64_t vs = 0, vp = 0;
                for (int k = 0; k < S.x[j].n; k++) { uint64_t t = S.x[j].t[k].c % p; for (int v = 0; v < s; v++) t = t * powmod(sx[v], (uint64_t)kexp(S.x[j].t[k].key, v), p) % p * powmod(sy[v], (uint64_t)kexp(S.x[j].t[k].key, s + v), p) % p; vs = (vs + t) % p; }
                for (int k = 0; k < P.x[j].n; k++) { uint64_t t = P.x[j].t[k].c % p; for (int v = 0; v < s; v++) t = t * powmod(sx[v], (uint64_t)kexp(P.x[j].t[k].key, v), p) % p * powmod(sy[v], (uint64_t)kexp(P.x[j].t[k].key, s + v), p) % p; vp = (vp + t) % p; }
                if (vs != ss[j] || vp != sp[j]) oknum = 0;
            }
        }
        /* 4. (2.3): V^i[a] V^j[b] = V^(i+j)[a^(p^j) b^(p^i)] for formal a, b (variables X0, Y0) */
        int ok23 = 1;
        for (int i = 0; i < s && okint; i++) for (int j = 0; j < s; j++) {
            if (ipow64(p, i > j ? i : j) * 2 > 31) continue;           /* exponent packing */
            wvec A, B, R; wvec_init(&A, s, 2 * s, p, slot, -1); wvec_init(&B, s, 2 * s, p, slot, -1); wvec_init(&R, s, 2 * s, p, slot, -1);
            wpoly_set_var(&A.x[i], 0, 1); wpoly_set_var(&B.x[j], s, 1);
            if (!wvec_mul(&R, &A, &B)) ok23 = 0;
            for (int h = 0; h < s; h++) {
                wpoly want; wpoly_init(&want, 2 * s, p, ipow64(p, s), slot, -1);
                if (h == i + j) { wpoly a, b; wpoly_init(&a, 2 * s, p, ipow64(p, s), slot, -1); wpoly_init(&b, 2 * s, p, ipow64(p, s), slot, -1);
                    wpoly_set_var(&a, 0, 1); wpoly_pow(&a, &a, ipow64(p, j)); wpoly_set_var(&b, s, 1); wpoly_pow(&b, &b, ipow64(p, i)); wpoly_mul(&want, &a, &b); wpoly_clear(&a); wpoly_clear(&b); }
                if (!wpoly_equal(&want, &R.x[h])) ok23 = 0;
                wpoly_clear(&want);
            }
            wvec_clear(&A); wvec_clear(&B); wvec_clear(&R);
        }
        /* 5. p X = V((X_j^p)_j): add X to itself p times */
        int okpV = 1;
        if (ipow64(p, s - 1) * p <= 31) {
            wvec acc; wvec_init(&acc, s, 2 * s, p, slot, -1);
            for (int j = 0; j < s; j++) wpoly_copy(&acc.x[j], &X.x[j]);
            for (uint64_t r = 1; r < p; r++) { wvec t; wvec_init(&t, s, 2 * s, p, slot, -1); if (!wvec_add(&t, &acc, &X)) okpV = 0; wvec_clear(&acc); acc = t; }
            for (int h = 0; h < s; h++) {
                wpoly want; wpoly_init(&want, 2 * s, p, ipow64(p, s), slot, -1);
                if (h > 0) { wpoly_set_var(&want, h - 1, 1); wpoly_pow(&want, &want, p); }
                if (!wpoly_equal(&want, &acc.x[h])) okpV = 0;
                wpoly_clear(&want);
            }
            wvec_clear(&acc);
        }
        int ok = okmap && okint && okhom && oknum && ok23 && okpV;
        if (!ok) fails++;
        if (!quiet || !ok)
            fprintf(o, "  W_%d(F_%llu): integer map bijective ring map %s; ring laws integral %s; weights/energy (Lemma 2.2) %s; laws = arithmetic mod p^s %s; (2.3) %s; pX = V(X^p) %s\n",
                    s, (unsigned long long)p, okmap ? "ok" : "FAIL", okint ? "ok" : "FAIL", okhom ? "ok" : "FAIL", oknum ? "ok" : "FAIL", ok23 ? "ok" : "FAIL", okpV ? "ok" : "skip/FAIL");
        if (!quiet && c == 0) {
            const char *nm[] = { "X0", "X1", "Y0", "Y1" };
            fprintf(o, "    e.g. over F_2:  (X+Y)_1 = "); wpoly_print(o, &S.x[1], nm, 20);
            fprintf(o, "    (XY)_1 = "); wpoly_print(o, &P.x[1], nm, 20); fprintf(o, "\n");
        }
        wvec_clear(&X); wvec_clear(&Y); wvec_clear(&S); wvec_clear(&P);
    }
    return fails;
}
