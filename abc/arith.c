/* arith.c — see arith.h. Deterministic Miller–Rabin for 64-bit n
 * (bases 2,3,5,7,11,13,17,19,23,29,31,37) and Brent's Pollard rho. */
#include "arith.h"
#include <stdio.h>
#include <string.h>

uint64_t gcd64(uint64_t a, uint64_t b) { while (b) { uint64_t t = a % b; a = b; b = t; } return a; }
uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m) { return (uint64_t)((u128)a * b % m); }
uint64_t powmod(uint64_t a, uint64_t e, uint64_t m)
{
    uint64_t r = 1 % m; a %= m;
    while (e) { if (e & 1) r = mulmod(r, a, m); a = mulmod(a, a, m); e >>= 1; }
    return r;
}

int is_prime(uint64_t n)
{
    static const uint64_t B[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37 };
    if (n < 2) return 0;
    for (int i = 0; i < 12; i++) { if (n % B[i] == 0) return n == B[i]; }
    uint64_t d = n - 1; int s = 0;
    while (!(d & 1)) { d >>= 1; s++; }
    for (int i = 0; i < 12; i++) {
        uint64_t x = powmod(B[i], d, n);
        if (x == 1 || x == n - 1) continue;
        int ok = 0;
        for (int r = 1; r < s; r++) { x = mulmod(x, x, n); if (x == n - 1) { ok = 1; break; } }
        if (!ok) return 0;
    }
    return 1;
}

static uint64_t rho(uint64_t n)
{
    if (!(n & 1)) return 2;
    for (uint64_t c = 1;; c++) {
        uint64_t y = 2, x = 2, g = 1, q = 1, ys = 2, m = 128, r = 1;
        do {
            x = y;
            for (uint64_t i = 0; i < r; i++) y = (mulmod(y, y, n) + c) % n;
            uint64_t k = 0;
            do {
                ys = y;
                for (uint64_t i = 0; i < m && i < r - k; i++) {
                    y = (mulmod(y, y, n) + c) % n;
                    q = mulmod(q, x > y ? x - y : y - x, n);
                }
                g = gcd64(q, n); k += m;
            } while (k < r && g == 1);
            r <<= 1;
        } while (g == 1);
        if (g == n) {
            do { ys = (mulmod(ys, ys, n) + c) % n; g = gcd64(x > ys ? x - ys : ys - x, n); } while (g == 1);
        }
        if (g != n) return g;
    }
}

static void add_prime(factors *f, uint64_t p)
{
    for (int i = 0; i < f->n; i++) if (f->p[i] == p) { f->e[i]++; return; }
    int i = f->n++;
    while (i > 0 && f->p[i - 1] > p) { f->p[i] = f->p[i - 1]; f->e[i] = f->e[i - 1]; i--; }
    f->p[i] = p; f->e[i] = 1;
}

static void factor_rec(uint64_t n, factors *f)
{
    if (n == 1) return;
    if (is_prime(n)) { add_prime(f, n); return; }
    uint64_t d = rho(n);
    factor_rec(d, f); factor_rec(n / d, f);
}

void factor(uint64_t n, factors *f)
{
    memset(f, 0, sizeof *f);
    if (n <= 1) return;
    for (uint64_t p = 2; p < 1000 && p * p <= n; p += (p == 2 ? 1 : 2))
        while (n % p == 0) { add_prime(f, p); n /= p; }
    factor_rec(n, f);
}

uint64_t radical_f(const factors *f) { uint64_t r = 1; for (int i = 0; i < f->n; i++) r *= f->p[i]; return r; }
uint64_t radical(uint64_t n) { factors f; factor(n, &f); return radical_f(&f); }
int val_p(uint64_t n, uint64_t p) { int v = 0; while (n && n % p == 0) { n /= p; v++; } return v; }

int sprint_factors(char *buf, int len, const factors *f)
{
    int k = 0;
    if (f->n == 0) return snprintf(buf, len, "1");
    for (int i = 0; i < f->n && k < len; i++) {
        k += snprintf(buf + k, len - k, "%s%llu", i ? "·" : "", (unsigned long long)f->p[i]);
        if (f->e[i] > 1 && k < len) k += snprintf(buf + k, len - k, "^%d", f->e[i]);
    }
    return k;
}
void print_factors(const factors *f) { char b[512]; sprint_factors(b, sizeof b, f); fputs(b, stdout); }
