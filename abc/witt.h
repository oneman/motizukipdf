/* witt.h — p-typical Witt vectors of length s over F_p, W_s(F_p).
 *
 * The paper (Section 2.1 and 2.3) works with Witt coordinates ("slots")
 * X_0..X_{s-1}; the ring laws are the integer polynomials making every
 * ghost component w_j(X) = sum_{i<=j} p^i X_i^{p^{j-i}} additive and
 * multiplicative, computed slot by slot from p^j F_j = C_j - sum_{i<j} p^i F_i^{p^{j-i}}.
 * The integer map n -> n*1 identifies Z/p^s with W_s(F_p). */
#ifndef ABC_WITT_H
#define ABC_WITT_H
#include <stdint.h>

#define WITT_MAXS 8
typedef struct { int s; uint64_t p; uint64_t x[WITT_MAXS]; } witt;

int  witt_ok(uint64_t p, int s);                         /* p prime, 1<=s<=8, p^(s+1) < 2^62 */
witt witt_zero(uint64_t p, int s);
witt witt_one(uint64_t p, int s);
witt witt_add(witt a, witt b);
witt witt_mul(witt a, witt b);
witt witt_of_int(uint64_t n, uint64_t p, int s);         /* the integer map */
uint64_t witt_ghost(const witt *a, int j);               /* w_j mod p^(j+1), slots lifted to [0,p) */
int  witt_check_iso(uint64_t p, int s, long *pairs);     /* exhaustive ring-hom + bijection check */
void witt_sprint(char *buf, int len, const witt *a);

#endif
