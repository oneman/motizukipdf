/* bn.h — arbitrary-precision integers and rationals.
 *
 * The probes of Section 4 have entries such as h(z) z^I with thousands of
 * digits, the Hermite transports of Section 7 have rational entries with
 * denominators dividing (m!)^(2 nu), and Theorem A's least-multiplier search
 * compares c^v with rad(abc)^(u+v).  None of this fits in 64 bits, so the
 * library carries its own small bignum: sign-magnitude, base 2^32 limbs,
 * schoolbook multiplication, Knuth's algorithm D for division.
 *
 * Every output argument may alias an input. */
#ifndef ABCP_BN_H
#define ABCP_BN_H
#include <stdint.h>
#include <stddef.h>

typedef struct { int neg; int n; int cap; uint32_t *d; } bn;   /* value = (neg?-1:1) * sum d[i] 2^(32 i) */
#define BN_INIT { 0, 0, 0, NULL }

void   bn_init(bn *a);
void   bn_clear(bn *a);
void   bn_set_i64(bn *a, int64_t v);
void   bn_set_u64(bn *a, uint64_t v);
void   bn_set(bn *r, const bn *a);
void   bn_swap(bn *a, bn *b);
int    bn_is_zero(const bn *a);
int    bn_sgn(const bn *a);
int    bn_cmp(const bn *a, const bn *b);
int    bn_cmp_abs(const bn *a, const bn *b);
int    bn_cmp_i64(const bn *a, int64_t v);
void   bn_neg(bn *r, const bn *a);
void   bn_abs(bn *r, const bn *a);
void   bn_add(bn *r, const bn *a, const bn *b);
void   bn_sub(bn *r, const bn *a, const bn *b);
void   bn_mul(bn *r, const bn *a, const bn *b);
void   bn_add_i64(bn *r, const bn *a, int64_t v);
void   bn_mul_i64(bn *r, const bn *a, int64_t v);
void   bn_divmod(bn *q, bn *r, const bn *a, const bn *b);  /* truncating; q or r may be NULL */
uint64_t bn_mod_u64(const bn *a, uint64_t m);              /* residue in [0, m) */
uint32_t bn_divmod_u32(bn *q, const bn *a, uint32_t m);    /* q = |a| / m, returns |a| mod m */
void   bn_pow(bn *r, const bn *a, unsigned long e);
void   bn_pow_u64(bn *r, uint64_t a, unsigned long e);
void   bn_gcd(bn *r, const bn *a, const bn *b);           /* >= 0 */
int    bn_val(const bn *a, uint64_t p);                   /* p-adic valuation, a != 0 */
void   bn_root_ceil(bn *r, const bn *a, unsigned k);      /* least r >= 0 with r^k >= a (a >= 0) */
size_t bn_bits(const bn *a);
double bn_log(const bn *a);                               /* natural log of |a|; -inf for 0 */
double bn_to_double(const bn *a);
int    bn_fits_i64(const bn *a);
int64_t bn_get_i64(const bn *a);
char  *bn_str(const bn *a);                               /* malloc'd decimal */
int    bn_sprint(char *buf, int len, const bn *a, int maxdig); /* abbreviates long numbers */
int    bn_parse(bn *a, const char *s);                    /* decimal, optional sign; 0 on error */
int    bn_digits10(const bn *a);

/* rationals n/d with d > 0 and gcd(n, d) = 1 */
typedef struct { bn n, d; } rat;
void   rat_init(rat *a);
void   rat_clear(rat *a);
void   rat_set_i64(rat *a, int64_t n, int64_t d);
void   rat_set_bn(rat *a, const bn *n);
void   rat_set(rat *r, const rat *a);
int    rat_is_zero(const rat *a);
int    rat_cmp(const rat *a, const rat *b);
void   rat_add(rat *r, const rat *a, const rat *b);
void   rat_sub(rat *r, const rat *a, const rat *b);
void   rat_mul(rat *r, const rat *a, const rat *b);
void   rat_div(rat *r, const rat *a, const rat *b);       /* b != 0 */
void   rat_neg(rat *r, const rat *a);
int    rat_is_int(const rat *a);
double rat_to_double(const rat *a);
int    rat_sprint(char *buf, int len, const rat *a);

#endif
