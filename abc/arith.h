/* arith.h — 64-bit integer arithmetic for the abc demo: gcd, primality,
 * factorisation (trial division + Pollard rho), radicals, valuations. */
#ifndef ABC_ARITH_H
#define ABC_ARITH_H
#include <stdint.h>

__extension__ typedef unsigned __int128 u128;

#define ABC_MAXF 64
typedef struct { uint64_t p[ABC_MAXF]; int e[ABC_MAXF]; int n; } factors;

uint64_t gcd64(uint64_t a, uint64_t b);
uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m);
uint64_t powmod(uint64_t a, uint64_t e, uint64_t m);
int      is_prime(uint64_t n);
void     factor(uint64_t n, factors *f);         /* sorted by prime */
uint64_t radical(uint64_t n);
uint64_t radical_f(const factors *f);
int      val_p(uint64_t n, uint64_t p);          /* p-adic valuation, n > 0 */
void     print_factors(const factors *f);        /* 2^4 · 3 · 7 */
int      sprint_factors(char *buf, int len, const factors *f);

#endif
