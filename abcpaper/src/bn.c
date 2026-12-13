/* bn.c — see bn.h */
#include "bn.h"
#include "nt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void *xrealloc(void *p, size_t n) { void *q = realloc(p, n ? n : 1); if (!q) { fprintf(stderr, "abcp: out of memory\n"); exit(3); } return q; }

void bn_init(bn *a) { a->neg = 0; a->n = 0; a->cap = 0; a->d = NULL; }
void bn_clear(bn *a) { free(a->d); bn_init(a); }
static void reserve(bn *a, int n) { if (a->cap < n) { a->d = xrealloc(a->d, sizeof(uint32_t) * (size_t)n); a->cap = n; } }
static void trim(bn *a) { while (a->n > 0 && a->d[a->n - 1] == 0) a->n--; if (a->n == 0) a->neg = 0; }
void bn_set_u64(bn *a, uint64_t v) { reserve(a, 2); a->d[0] = (uint32_t)v; a->d[1] = (uint32_t)(v >> 32); a->n = 2; a->neg = 0; trim(a); }
void bn_set_i64(bn *a, int64_t v) { if (v < 0) { bn_set_u64(a, (uint64_t)(-(v + 1)) + 1); a->neg = 1; } else bn_set_u64(a, (uint64_t)v); }
void bn_set(bn *r, const bn *a) { if (r == a) return; reserve(r, a->n); if (a->n) memcpy(r->d, a->d, sizeof(uint32_t) * (size_t)a->n); r->n = a->n; r->neg = a->neg; }
void bn_swap(bn *a, bn *b) { bn t = *a; *a = *b; *b = t; }
int bn_is_zero(const bn *a) { return a->n == 0; }
int bn_sgn(const bn *a) { return a->n == 0 ? 0 : (a->neg ? -1 : 1); }

static int mag_cmp(const uint32_t *a, int an, const uint32_t *b, int bn_)
{
    if (an != bn_) return an < bn_ ? -1 : 1;
    for (int i = an - 1; i >= 0; i--) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
int bn_cmp_abs(const bn *a, const bn *b) { return mag_cmp(a->d, a->n, b->d, b->n); }
int bn_cmp(const bn *a, const bn *b)
{
    int sa = bn_sgn(a), sb = bn_sgn(b);
    if (sa != sb) return sa < sb ? -1 : 1;
    int c = bn_cmp_abs(a, b);
    return sa < 0 ? -c : c;
}
int bn_cmp_i64(const bn *a, int64_t v) { bn t = BN_INIT; bn_set_i64(&t, v); int c = bn_cmp(a, &t); bn_clear(&t); return c; }

/* r = |a| + |b| (r has room for max+1) */
static int mag_add(uint32_t *r, const uint32_t *a, int an, const uint32_t *b, int bn_)
{
    if (an < bn_) { const uint32_t *t = a; a = b; b = t; int x = an; an = bn_; bn_ = x; }
    uint64_t c = 0; int i;
    for (i = 0; i < bn_; i++) { c += (uint64_t)a[i] + b[i]; r[i] = (uint32_t)c; c >>= 32; }
    for (; i < an; i++) { c += a[i]; r[i] = (uint32_t)c; c >>= 32; }
    r[i] = (uint32_t)c;
    return an + 1;
}
/* r = |a| - |b|, |a| >= |b| */
static int mag_sub(uint32_t *r, const uint32_t *a, int an, const uint32_t *b, int bn_)
{
    int64_t c = 0; int i;
    for (i = 0; i < bn_; i++) { c += (int64_t)a[i] - b[i]; r[i] = (uint32_t)c; c = c < 0 ? -1 : 0; }
    for (; i < an; i++) { c += a[i]; r[i] = (uint32_t)c; c = c < 0 ? -1 : 0; }
    return an;
}

static void addsub(bn *r, const bn *a, const bn *b, int bneg)
{
    int an = a->n, bnn = b->n, aneg = a->neg;
    uint32_t *t = xrealloc(NULL, sizeof(uint32_t) * (size_t)((an > bnn ? an : bnn) + 1));
    int n, neg;
    if (aneg == bneg) { n = mag_add(t, a->d, an, b->d, bnn); neg = aneg; }
    else {
        int c = mag_cmp(a->d, an, b->d, bnn);
        if (c >= 0) { n = mag_sub(t, a->d, an, b->d, bnn); neg = aneg; }
        else { n = mag_sub(t, b->d, bnn, a->d, an); neg = bneg; }
    }
    free(r->d); r->d = t; r->cap = (an > bnn ? an : bnn) + 1; r->n = n; r->neg = neg; trim(r);
}
void bn_add(bn *r, const bn *a, const bn *b) { addsub(r, a, b, b->n ? b->neg : 0); }
void bn_sub(bn *r, const bn *a, const bn *b) { addsub(r, a, b, b->n ? !b->neg : 0); }
void bn_neg(bn *r, const bn *a) { bn_set(r, a); if (r->n) r->neg = !r->neg; }
void bn_abs(bn *r, const bn *a) { bn_set(r, a); r->neg = 0; }

void bn_mul(bn *r, const bn *a, const bn *b)
{
    if (!a->n || !b->n) { r->n = 0; r->neg = 0; return; }
    int n = a->n + b->n;
    uint32_t *t = calloc((size_t)n, sizeof(uint32_t));
    if (!t) { fprintf(stderr, "abcp: out of memory\n"); exit(3); }
    for (int i = 0; i < a->n; i++) {
        uint64_t c = 0, ai = a->d[i];
        if (!ai) continue;
        for (int j = 0; j < b->n; j++) { c += ai * b->d[j] + t[i + j]; t[i + j] = (uint32_t)c; c >>= 32; }
        int k = i + b->n;
        while (c) { c += t[k]; t[k] = (uint32_t)c; c >>= 32; k++; }
    }
    int neg = a->neg != b->neg;
    free(r->d); r->d = t; r->cap = n; r->n = n; r->neg = neg; trim(r);
}
void bn_add_i64(bn *r, const bn *a, int64_t v) { bn t = BN_INIT; bn_set_i64(&t, v); bn_add(r, a, &t); bn_clear(&t); }
void bn_mul_i64(bn *r, const bn *a, int64_t v) { bn t = BN_INIT; bn_set_i64(&t, v); bn_mul(r, a, &t); bn_clear(&t); }

uint32_t bn_divmod_u32(bn *q, const bn *a, uint32_t m)
{
    uint64_t k = 0;
    uint32_t *t = q ? xrealloc(NULL, sizeof(uint32_t) * (size_t)(a->n ? a->n : 1)) : NULL;
    for (int j = a->n - 1; j >= 0; j--) { uint64_t cur = (k << 32) | a->d[j]; if (t) t[j] = (uint32_t)(cur / m); k = cur % m; }
    if (q) { int neg = a->neg; int n = a->n; free(q->d); q->d = t; q->cap = n ? n : 1; q->n = n; q->neg = neg; trim(q); }
    return (uint32_t)k;
}

/* Knuth D: u (m limbs) / v (n limbs, n >= 2, v[n-1] != 0), m >= n */
static void mag_divmod(uint32_t *q, uint32_t *r, const uint32_t *u, int m, const uint32_t *v, int n)
{
    const uint64_t B = 1ULL << 32;
    int s = __builtin_clz(v[n - 1]), i, j;
    uint32_t *vn = xrealloc(NULL, sizeof(uint32_t) * (size_t)n), *un = xrealloc(NULL, sizeof(uint32_t) * (size_t)(m + 1));
    for (i = n - 1; i > 0; i--) vn[i] = (v[i] << s) | (s ? (uint32_t)((uint64_t)v[i - 1] >> (32 - s)) : 0);
    vn[0] = v[0] << s;
    un[m] = s ? (uint32_t)((uint64_t)u[m - 1] >> (32 - s)) : 0;
    for (i = m - 1; i > 0; i--) un[i] = (u[i] << s) | (s ? (uint32_t)((uint64_t)u[i - 1] >> (32 - s)) : 0);
    un[0] = u[0] << s;
    for (j = m - n; j >= 0; j--) {
        uint64_t num = ((uint64_t)un[j + n] << 32) | un[j + n - 1];
        uint64_t qhat = num / vn[n - 1], rhat = num % vn[n - 1];
        while (qhat >= B || qhat * vn[n - 2] > ((rhat << 32) | un[j + n - 2])) {
            qhat--; rhat += vn[n - 1];
            if (rhat >= B) break;
        }
        int64_t t, k = 0;
        for (i = 0; i < n; i++) {
            uint64_t p = qhat * vn[i];
            t = (int64_t)un[i + j] - k - (int64_t)(p & 0xFFFFFFFFULL);
            un[i + j] = (uint32_t)t;
            k = (int64_t)(p >> 32) - (t >> 32);
        }
        t = (int64_t)un[j + n] - k; un[j + n] = (uint32_t)t;
        q[j] = (uint32_t)qhat;
        if (t < 0) {
            q[j]--; uint64_t c = 0;
            for (i = 0; i < n; i++) { c += (uint64_t)un[i + j] + vn[i]; un[i + j] = (uint32_t)c; c >>= 32; }
            un[j + n] += (uint32_t)c;
        }
    }
    if (r) for (i = 0; i < n; i++) r[i] = (un[i] >> s) | (s ? (uint32_t)((uint64_t)un[i + 1] << (32 - s)) : 0);
    free(vn); free(un);
}

void bn_divmod(bn *q, bn *r, const bn *a, const bn *b)
{
    if (!b->n) { fprintf(stderr, "abcp: division by zero\n"); exit(3); }
    int qneg = a->neg != b->neg, rneg = a->neg;
    if (bn_cmp_abs(a, b) < 0) { if (r) bn_set(r, a); if (q) { q->n = 0; q->neg = 0; } return; }
    if (b->n == 1) {
        bn tq = BN_INIT; uint32_t rem = bn_divmod_u32(&tq, a, b->d[0]);
        tq.neg = tq.n ? qneg : 0;
        if (r) { bn_set_u64(r, rem); r->neg = r->n ? rneg : 0; }
        if (q) bn_swap(q, &tq);
        bn_clear(&tq); return;
    }
    int m = a->n, n = b->n;
    uint32_t *tq = calloc((size_t)(m - n + 1), sizeof(uint32_t)), *tr = calloc((size_t)n, sizeof(uint32_t));
    mag_divmod(tq, tr, a->d, m, b->d, n);
    if (q) { free(q->d); q->d = tq; q->cap = m - n + 1; q->n = m - n + 1; q->neg = qneg; trim(q); } else free(tq);
    if (r) { free(r->d); r->d = tr; r->cap = n; r->n = n; r->neg = rneg; trim(r); } else free(tr);
}

uint64_t bn_mod_u64(const bn *a, uint64_t m)
{
    u128 k = 0;
    for (int j = a->n - 1; j >= 0; j--) k = ((k << 32) | a->d[j]) % m;
    uint64_t res = (uint64_t)k;
    if (a->neg && res) res = m - res;
    return res;
}

void bn_pow(bn *r, const bn *a, unsigned long e)
{
    bn base = BN_INIT, acc = BN_INIT;
    bn_set(&base, a); bn_set_u64(&acc, 1);
    while (e) { if (e & 1) bn_mul(&acc, &acc, &base); e >>= 1; if (e) bn_mul(&base, &base, &base); }
    bn_swap(r, &acc); bn_clear(&base); bn_clear(&acc);
}
void bn_pow_u64(bn *r, uint64_t a, unsigned long e) { bn t = BN_INIT; bn_set_u64(&t, a); bn_pow(r, &t, e); bn_clear(&t); }

void bn_gcd(bn *r, const bn *a, const bn *b)
{
    bn x = BN_INIT, y = BN_INIT, t = BN_INIT;
    bn_abs(&x, a); bn_abs(&y, b);
    while (y.n) { bn_divmod(NULL, &t, &x, &y); bn_swap(&x, &y); bn_swap(&y, &t); }
    bn_swap(r, &x); bn_clear(&x); bn_clear(&y); bn_clear(&t);
}

int bn_val(const bn *a, uint64_t p)
{
    if (!a->n) return 1 << 30;
    bn t = BN_INIT, q = BN_INIT; bn_set(&t, a);
    int v = 0;
    if (p < (1ULL << 32)) {
        for (;;) { bn tmp = BN_INIT; uint32_t rem = bn_divmod_u32(&tmp, &t, (uint32_t)p); if (rem) { bn_clear(&tmp); break; } bn_swap(&t, &tmp); bn_clear(&tmp); v++; }
    } else {
        bn P = BN_INIT, rr = BN_INIT; bn_set_u64(&P, p);
        for (;;) { bn_divmod(&q, &rr, &t, &P); if (rr.n) break; bn_swap(&t, &q); v++; }
        bn_clear(&P); bn_clear(&rr);
    }
    bn_clear(&t); bn_clear(&q);
    return v;
}

size_t bn_bits(const bn *a) { if (!a->n) return 0; return (size_t)(a->n - 1) * 32 + (size_t)(32 - __builtin_clz(a->d[a->n - 1])); }

void bn_root_ceil(bn *r, const bn *a, unsigned k)
{
    if (bn_sgn(a) <= 0) { bn_set_u64(r, 0); return; }
    if (k <= 1) { bn_set(r, a); return; }
    size_t b = bn_bits(a) / k + 2;
    bn lo = BN_INIT, hi = BN_INIT, mid = BN_INIT, pw = BN_INIT, one = BN_INIT;
    bn_set_u64(&one, 1); bn_set_u64(&lo, 0);
    bn_pow_u64(&hi, 2, b);                 /* hi^k >= a */
    while (1) {                            /* invariant: lo^k < a <= hi^k */
        bn_sub(&mid, &hi, &lo);
        if (bn_cmp(&mid, &one) <= 0) break;
        bn_add(&mid, &lo, &hi); bn_divmod_u32(&mid, &mid, 2);
        bn_pow(&pw, &mid, k);
        if (bn_cmp(&pw, a) >= 0) bn_set(&hi, &mid); else bn_set(&lo, &mid);
    }
    bn_swap(r, &hi);
    bn_clear(&lo); bn_clear(&hi); bn_clear(&mid); bn_clear(&pw); bn_clear(&one);
}

double bn_log(const bn *a)
{
    if (!a->n) return -INFINITY;
    if (a->n == 1) return log((double)a->d[0]);
    double x = (double)a->d[a->n - 1] * 4294967296.0 + (double)a->d[a->n - 2];
    return log(x) + 32.0 * (a->n - 2) * 0.69314718055994530942;
}
double bn_to_double(const bn *a)
{
    double x = 0;
    for (int i = a->n - 1; i >= 0; i--) x = x * 4294967296.0 + a->d[i];
    return a->neg ? -x : x;
}
int bn_fits_i64(const bn *a) { if (a->n <= 1) return 1; if (a->n > 2) return 0; uint64_t v = ((uint64_t)a->d[1] << 32) | a->d[0]; return a->neg ? v <= (1ULL << 63) : v < (1ULL << 63); }
int64_t bn_get_i64(const bn *a)
{
    uint64_t v = 0;
    if (a->n > 0) v = a->d[0];
    if (a->n > 1) v |= (uint64_t)a->d[1] << 32;
    return a->neg ? (int64_t)(0 - v) : (int64_t)v;
}

char *bn_str(const bn *a)
{
    size_t cap = (size_t)a->n * 10 + 3;
    char *out = xrealloc(NULL, cap), *p = out + cap - 1;
    *p = 0;
    bn t = BN_INIT; bn_abs(&t, a);
    if (!t.n) *--p = '0';
    while (t.n) {
        uint32_t rem = bn_divmod_u32(&t, &t, 1000000000u);
        for (int i = 0; i < 9; i++) { *--p = (char)('0' + rem % 10); rem /= 10; if (!t.n && !rem) break; }
    }
    if (a->neg && a->n) *--p = '-';
    bn_clear(&t);
    memmove(out, p, strlen(p) + 1);
    return out;
}
int bn_digits10(const bn *a) { char *s = bn_str(a); int n = (int)strlen(s) - (s[0] == '-'); free(s); return n; }
int bn_sprint(char *buf, int len, const bn *a, int maxdig)
{
    char *s = bn_str(a);
    int n = (int)strlen(s), r;
    if (maxdig <= 0 || n <= maxdig) r = snprintf(buf, len, "%s", s);
    else { int h = maxdig / 2; r = snprintf(buf, len, "%.*s…%s (%d digits)", h, s, s + n - h, n - (s[0] == '-')); }
    free(s);
    return r;
}
int bn_parse(bn *a, const char *s)
{
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-' || *s == '+') { neg = *s == '-'; s++; }
    if (!*s) return 0;
    bn_set_u64(a, 0);
    bn ten9 = BN_INIT; bn_set_u64(&ten9, 1000000000u);
    while (*s) {
        uint32_t chunk = 0, mul = 1; int k = 0;
        while (*s && k < 9) { if (*s < '0' || *s > '9') { bn_clear(&ten9); return 0; } chunk = chunk * 10 + (uint32_t)(*s - '0'); mul *= 10; s++; k++; }
        bn m = BN_INIT; bn_set_u64(&m, mul); bn_mul(a, a, &m); bn_add_i64(a, a, chunk); bn_clear(&m);
    }
    bn_clear(&ten9);
    if (neg && a->n) a->neg = 1;
    return 1;
}

/* ---------------- rationals ---------------- */
void rat_init(rat *a) { bn_init(&a->n); bn_init(&a->d); bn_set_u64(&a->d, 1); }
void rat_clear(rat *a) { bn_clear(&a->n); bn_clear(&a->d); }
static void rat_norm(rat *a)
{
    if (a->d.neg) { a->d.neg = 0; if (a->n.n) a->n.neg = !a->n.neg; }
    if (!a->n.n) { bn_set_u64(&a->d, 1); return; }
    bn g = BN_INIT; bn_gcd(&g, &a->n, &a->d);
    if (bn_cmp_i64(&g, 1) != 0) { bn_divmod(&a->n, NULL, &a->n, &g); bn_divmod(&a->d, NULL, &a->d, &g); }
    bn_clear(&g);
}
void rat_set_i64(rat *a, int64_t n, int64_t d) { bn_set_i64(&a->n, n); bn_set_i64(&a->d, d); rat_norm(a); }
void rat_set_bn(rat *a, const bn *n) { bn_set(&a->n, n); bn_set_u64(&a->d, 1); }
void rat_set(rat *r, const rat *a) { bn_set(&r->n, &a->n); bn_set(&r->d, &a->d); }
int rat_is_zero(const rat *a) { return a->n.n == 0; }
int rat_is_int(const rat *a) { return bn_cmp_i64(&a->d, 1) == 0; }
void rat_add(rat *r, const rat *a, const rat *b)
{
    bn x = BN_INIT, y = BN_INIT, d = BN_INIT;
    bn_mul(&x, &a->n, &b->d); bn_mul(&y, &b->n, &a->d); bn_mul(&d, &a->d, &b->d);
    bn_add(&r->n, &x, &y); bn_swap(&r->d, &d); rat_norm(r);
    bn_clear(&x); bn_clear(&y); bn_clear(&d);
}
void rat_neg(rat *r, const rat *a) { rat_set(r, a); bn_neg(&r->n, &r->n); }
void rat_sub(rat *r, const rat *a, const rat *b) { rat t; rat_init(&t); rat_neg(&t, b); rat_add(r, a, &t); rat_clear(&t); }
void rat_mul(rat *r, const rat *a, const rat *b)
{
    bn x = BN_INIT, y = BN_INIT;
    bn_mul(&x, &a->n, &b->n); bn_mul(&y, &a->d, &b->d);
    bn_swap(&r->n, &x); bn_swap(&r->d, &y); rat_norm(r);
    bn_clear(&x); bn_clear(&y);
}
void rat_div(rat *r, const rat *a, const rat *b)
{
    bn x = BN_INIT, y = BN_INIT;
    bn_mul(&x, &a->n, &b->d); bn_mul(&y, &a->d, &b->n);
    bn_swap(&r->n, &x); bn_swap(&r->d, &y); rat_norm(r);
    bn_clear(&x); bn_clear(&y);
}
int rat_cmp(const rat *a, const rat *b)
{
    bn x = BN_INIT, y = BN_INIT;
    bn_mul(&x, &a->n, &b->d); bn_mul(&y, &b->n, &a->d);
    int c = bn_cmp(&x, &y); bn_clear(&x); bn_clear(&y); return c;
}
double rat_to_double(const rat *a)
{
    double ln = bn_log(&a->n) - bn_log(&a->d);
    if (!a->n.n) return 0;
    double v = exp(ln);
    return a->n.neg ? -v : v;
}
int rat_sprint(char *buf, int len, const rat *a)
{
    char *n = bn_str(&a->n), *d = bn_str(&a->d);
    int r = rat_is_int(a) ? snprintf(buf, len, "%s", n) : snprintf(buf, len, "%s/%s", n, d);
    free(n); free(d); return r;
}
