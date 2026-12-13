/* witt.h — p-typical Witt vectors of length s and Witt jets (Section 2).
 *
 * Data types
 *   wnum   a Witt vector over F_p given by its s slots (X_0 = base)
 *   wpoly  a polynomial in slot variables with coefficients mod p^K, each
 *          variable carrying the weight p^j of its slot (Section 2.1) and the
 *          energy j p^j (Section 2.3); products can be truncated at a weight
 *   wvec   a Witt vector whose slots are wpolys (a "ring polynomial" value)
 *
 * Processes
 *   witt_int_to_slots     the integer map Z/p^s -> W_s(F_p)
 *   witt_ghost            ghost components w_j = sum_i p^i X_i^(p^(j-i))
 *   wvec_add / wvec_mul   the ring laws, slot by slot from
 *                         p^j F_j = C_j - sum_{i<j} p^i F_i^(p^(j-i))  (Section 2.3)
 *   witt_jet              g(z + Delta) truncated at weight D  (the jet through weight D)
 *   witt_checks           exhaustive and symbolic checks of the facts the paper recalls */
#ifndef ABCP_WITT_H
#define ABCP_WITT_H
#include <stdint.h>
#include <stdio.h>

#define W_MAXS 6
#define W_MAXV 12      /* variables in a wpoly */

typedef struct { uint64_t p; int s; uint64_t x[W_MAXS]; } wnum;

typedef struct { uint64_t key; uint64_t c; } wterm;          /* key: 5 bits of exponent per variable */
typedef struct {
    int nv; uint64_t mod;           /* coefficients mod `mod` */
    uint64_t p; int slot[W_MAXV];   /* variable v is slot slot[v] of some Witt vector: weight p^slot */
    long D;                         /* truncation weight (< 0: none) */
    int n, cap; wterm *t;
} wpoly;
typedef struct { int s; wpoly x[W_MAXS]; } wvec;

int      witt_ok(uint64_t p, int s);
void     witt_int_to_slots(uint64_t n, uint64_t p, int s, uint64_t *slots);   /* n mod p^s */
uint64_t witt_slots_to_int(const uint64_t *slots, uint64_t p, int s);
uint64_t witt_ghost(const uint64_t *slots, uint64_t p, int j);                /* w_j mod p^(j+1) */
uint64_t witt_teich(uint64_t a, uint64_t p, int s);                           /* [a] as an integer mod p^s */

void wpoly_init(wpoly *f, int nv, uint64_t p, uint64_t mod, const int *slot, long D);
void wpoly_clear(wpoly *f);
void wpoly_copy(wpoly *r, const wpoly *a);
void wpoly_set_const(wpoly *f, uint64_t c);
void wpoly_set_var(wpoly *f, int v, uint64_t c);       /* c * X_v */
void wpoly_add(wpoly *r, const wpoly *a, const wpoly *b);
void wpoly_sub(wpoly *r, const wpoly *a, const wpoly *b);
void wpoly_mul(wpoly *r, const wpoly *a, const wpoly *b);
void wpoly_pow(wpoly *r, const wpoly *a, uint64_t e);
void wpoly_scale(wpoly *r, const wpoly *a, uint64_t c);
long wpoly_weight(const wpoly *f, uint64_t key);
long wpoly_energy(const wpoly *f, uint64_t key);
long wpoly_index(const wpoly *f);                      /* least weight of a nonzero monomial; -1 for 0 */
void wpoly_print(FILE *o, const wpoly *f, const char **names, int maxterms);
int  wpoly_equal(const wpoly *a, const wpoly *b);

void wvec_init(wvec *v, int s, int nv, uint64_t p, const int *slot, long D);
void wvec_clear(wvec *v);
/* the ring laws over Z/p^s, inputs and outputs reduced mod p (lifts in [0, p)) */
int  wvec_add(wvec *r, const wvec *a, const wvec *b);
int  wvec_mul(wvec *r, const wvec *a, const wvec *b);

/* `abcp witt` */
int witt_report(FILE *o, uint64_t p, int s, uint64_t z, long D, int verbose);
int witt_selftest(FILE *o, int quiet);

#endif
