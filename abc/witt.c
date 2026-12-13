/* witt.c — see witt.h */
#include "witt.h"
#include "arith.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t ipow(uint64_t b, int e) { uint64_t r = 1; while (e-- > 0) r *= b; return r; }

int witt_ok(uint64_t p, int s)
{
    if (s < 1 || s > WITT_MAXS || !is_prime(p)) return 0;
    long double v = 1; for (int i = 0; i <= s; i++) v *= p;
    return v < 4.0e18L;
}
witt witt_zero(uint64_t p, int s) { witt w; memset(&w, 0, sizeof w); w.p = p; w.s = s; return w; }
witt witt_one(uint64_t p, int s)  { witt w = witt_zero(p, s); w.x[0] = 1 % p; return w; }

uint64_t witt_ghost(const witt *a, int j)
{
    uint64_t m = ipow(a->p, j + 1), g = 0;
    for (int i = 0; i <= j; i++) {
        uint64_t t = powmod(a->x[i], ipow(a->p, j - i), m);
        g = (g + mulmod(ipow(a->p, i) % m, t, m)) % m;
    }
    return g;
}

/* given C_j mod p^(j+1) for every j, recover the slots */
static witt from_ghost_targets(uint64_t p, int s, const uint64_t *C)
{
    witt r = witt_zero(p, s);
    for (int j = 0; j < s; j++) {
        uint64_t m = ipow(p, j + 1), acc = C[j] % m;
        for (int i = 0; i < j; i++) {
            uint64_t t = mulmod(ipow(p, i) % m, powmod(r.x[i], ipow(p, j - i), m), m);
            acc = (acc + m - t) % m;
        }
        uint64_t pj = ipow(p, j);
        if (acc % pj) { fprintf(stderr, "witt: integrality failed at slot %d (p=%llu)\n", j, (unsigned long long)p); exit(2); }
        r.x[j] = (acc / pj) % p;
    }
    return r;
}

witt witt_add(witt a, witt b)
{
    uint64_t C[WITT_MAXS];
    for (int j = 0; j < a.s; j++) { uint64_t m = ipow(a.p, j + 1); C[j] = (witt_ghost(&a, j) + witt_ghost(&b, j)) % m; }
    return from_ghost_targets(a.p, a.s, C);
}
witt witt_mul(witt a, witt b)
{
    uint64_t C[WITT_MAXS];
    for (int j = 0; j < a.s; j++) { uint64_t m = ipow(a.p, j + 1); C[j] = mulmod(witt_ghost(&a, j), witt_ghost(&b, j), m); }
    return from_ghost_targets(a.p, a.s, C);
}

witt witt_of_int(uint64_t n, uint64_t p, int s)
{
    witt r = witt_zero(p, s), d = witt_one(p, s);
    while (n) { if (n & 1) r = witt_add(r, d); d = witt_add(d, d); n >>= 1; }
    return r;
}

static uint64_t code(const witt *a) { uint64_t c = 0; for (int i = a->s - 1; i >= 0; i--) c = c * a->p + a->x[i]; return c; }

int witt_check_iso(uint64_t p, int s, long *pairs)
{
    uint64_t q = ipow(p, s);
    witt *img = malloc(q * sizeof *img);
    char *seen = calloc(q, 1);
    int ok = 1;
    for (uint64_t n = 0; n < q; n++) {
        img[n] = witt_of_int(n, p, s);
        uint64_t c = code(&img[n]);
        if (seen[c]) ok = 0;
        seen[c] = 1;
        for (int j = 0; j < s; j++) if (witt_ghost(&img[n], j) != n % ipow(p, j + 1)) ok = 0;
    }
    { witt z = witt_of_int(q, p, s); for (int i = 0; i < s; i++) if (z.x[i]) ok = 0; }
    long cnt = 0;
    for (uint64_t a = 0; a < q && ok; a++)
        for (uint64_t b = 0; b < q && ok; b++) {
            witt sa = witt_add(img[a], img[b]), mu = witt_mul(img[a], img[b]);
            if (code(&sa) != code(&img[(a + b) % q])) ok = 0;
            if (code(&mu) != code(&img[(a * b) % q])) ok = 0;
            cnt++;
        }
    free(img); free(seen);
    if (pairs) *pairs = cnt;
    return ok;
}

void witt_sprint(char *buf, int len, const witt *a)
{
    int k = snprintf(buf, len, "(");
    for (int i = 0; i < a->s && k < len; i++) k += snprintf(buf + k, len - k, "%s%llu", i ? ", " : "", (unsigned long long)a->x[i]);
    if (k < len) snprintf(buf + k, len - k, ")");
}
