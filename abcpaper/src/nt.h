/* nt.h — 64-bit number theory: gcd, modular powers, Miller–Rabin, Pollard rho,
 * radicals, valuations.  Used for the primes of a triple, the residue fields
 * F_p of the certificates and the small moduli p^s of the Witt rings. */
#ifndef ABCP_NT_H
#define ABCP_NT_H
#include <stdint.h>

__extension__ typedef unsigned __int128 u128;
__extension__ typedef __int128 i128;

#define NT_MAXF 64
typedef struct { uint64_t p[NT_MAXF]; long e[NT_MAXF]; int n; } factors;

uint64_t gcd64(uint64_t a, uint64_t b);
uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m);
uint64_t powmod(uint64_t a, uint64_t e, uint64_t m);
uint64_t invmod(uint64_t a, uint64_t m);          /* 0 if not invertible */
uint64_t ipow64(uint64_t b, int e);               /* no overflow check */
int      is_prime(uint64_t n);
uint64_t next_prime(uint64_t n);                  /* least prime >= n */
void     factor(uint64_t n, factors *f);          /* sorted by prime */
void     factors_add(factors *f, uint64_t p, long e);
void     factors_merge(factors *dst, const factors *src);
uint64_t radical64(uint64_t n);
int      val_p64(uint64_t n, uint64_t p);
int      sprint_factors(char *buf, int len, const factors *f);   /* 2^4·3·7 */

/* splitmix64: deterministic pseudo-random numbers for the checks */
uint64_t rng_next(uint64_t *state);
uint64_t rng_below(uint64_t *state, uint64_t n);

#endif
