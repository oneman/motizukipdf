/* params.h — the order of choices and the size of every constant.
 *
 * Data types
 *   huge      a positive number held as exp^h(v): h iterated natural exponentials of v
 *   chain     the constants of Theorem 2.1 / Section 8 / Section 11 / Section 12 for one
 *             (eta, s, n), computed in the order the paper fixes them, ending with the least
 *             B for which (12.1) and the final contradiction (12.6) hold
 * Processes
 *   chain_build / chain_print     the numeric chain for a chosen (small) Witt length s
 *   paper_sizes                   Appendix A and Theorems A, D at the paper's own s = 2^ceil(10^9/eta) */
#ifndef ABCP_PARAMS_H
#define ABCP_PARAMS_H
#include <stdio.h>
#include "tensor.h"

typedef struct { int h; double v; } huge;
huge huge_log(double lg);           /* e^lg */
void huge_sprint(char *b, int len, huge x);

typedef struct {
    double eta, eps, zeta, rho, c, Cstar; int s, n, E; long U0;
    double L0, W0, gamma, a, beta, logCdim, r0, cexp, lambda, kappa, Cmask;
    fourpts f;
    double sigma0, alpha0, Lc;
    double B121a, B121b, B126, Bmin, Bappendix;
    double logN, logmstar, logLambda, Lminus, Lplus;
} chain;
void chain_build(chain *c, double eta, int s, int n);
void chain_print(FILE *o, const chain *c);
void paper_sizes(FILE *o, double eta, double epsA);
#endif
