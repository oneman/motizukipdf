/* params.c — see params.h */
#include "params.h"
#include <math.h>
#include <string.h>

huge huge_log(double lg) { huge x; if (lg < 700) { x.h = 0; x.v = exp(lg); } else { x.h = 1; x.v = lg; } return x; }
void huge_sprint(char *b, int len, huge x)
{
    while (x.h > 0 && x.v < 700) { x.v = exp(x.v); x.h--; }
    if (x.h == 0) { snprintf(b, len, "%.4g", x.v); return; }
    int k = 0;
    for (int i = 0; i < x.h && k < len; i++) k += snprintf(b + k, len - k, "e^");
    if (k < len) snprintf(b + k, len - k, "(%.4g)", x.v);
}

void chain_build(chain *c, double eta, int s, int n)
{
    memset(c, 0, sizeof *c);
    c->eta = eta; c->s = s; c->n = n;
    c->eps = eta / 1000; c->E = (int)ceil(3 / c->eps); c->U0 = (long)c->E * (c->E + 1) / 2;
    c->zeta = eta / 4; c->rho = c->eps / (400.0 * s); c->c = 1e-4; c->Cstar = s + 4;
    c->L0 = 4.0 * s * s; c->W0 = (s + 2.0) * (s + 1) * s / 6;
    /* (8.7) */
    c->gamma = fmin(1, c->c / (4 * c->Cstar));
    c->a = 0.25 * fmin(1, c->rho * c->gamma);
    c->beta = c->a / c->L0;
    c->logCdim = c->W0 * log(2 * c->L0 / c->a);
    /* (8.8) */
    c->r0 = 1 + 1 / (8.0 * s); c->cexp = 1 / (64.0 * s);
    c->lambda = c->cexp / (2 * c->W0);
    double J = 1000;
    c->kappa = 10 * J / c->beta;
    double jj = ceil(log((c->kappa + 1) / c->lambda) / log(c->r0) - 1e-12);
    c->Cmask = pow(c->r0, jj);
    /* Section 11.1 */
    fourpts_build(&c->f, c->Cmask, c->beta, c->lambda, J);
    /* Proposition 11.2 */
    c->sigma0 = c->zeta / 2; c->alpha0 = c->sigma0 / (2 * (c->sigma0 + 20));
    c->Lc = 1 + c->f.w * log(3 / (pow(2, c->alpha0) - 1));
    /* (12.1) and (12.6) */
    c->B121a = 4 * log(4.0) / (c->beta * c->lambda);
    c->B121b = (c->f.G * c->logCdim + c->f.MT) / (19 * c->f.c0);
    c->B126 = (c->Lc + c->f.MT + c->f.AT * c->logCdim + (2 * c->f.w + c->f.e) * log(2.0)) / (85 * c->f.e);
    c->Bmin = fmax(1, fmax(c->B121a, fmax(c->B121b, c->B126)));
    c->Bappendix = pow(s, 100);
    c->logN = J * n * c->Bmin; c->logmstar = 100.0 * n * c->Bmin; c->logLambda = log(64 / c->zeta) + c->logmstar;
    c->Lminus = c->Bmin / (2 * c->W0); c->Lplus = c->Cmask * c->Lminus;
}

void chain_print(FILE *o, const chain *c)
{
    char b1[64], b2[64], b3[64];
    fprintf(o, "== Theorem 2.1 / Sections 8, 11, 12: the constants in the order the paper fixes them ==\n");
    fprintf(o, "  eta = %g, Witt length s = %d (illustrative; the paper needs s = 2^ceil(10^9/eta)), channels n = %d\n", c->eta, c->s, c->n);
    fprintf(o, "  Section 4:  eps = eta/1000 = %g, E = ceil(3/eps) = %d, U0 = %ld, zeta = eta/4 = %g, C* = s + 4 = %g\n", c->eps, c->E, c->U0, c->zeta, c->Cstar);
    fprintf(o, "  Prop 3.1:   rho = tau = eps/(400 s) = %.4g, T0 = s^6 = %.0f\n", c->rho, pow(c->s, 6));
    fprintf(o, "  (8.7):      gamma = min(1, c/(4C*)) = %.4g, a = min(1, rho gamma)/4 = %.4g, beta = a/L0 = %.4g, log C_dim = W0 log(2L0/a) = %.4g  (L0 = %g, W0 = %g, c = 1e-4)\n",
            c->gamma, c->a, c->beta, c->logCdim, c->L0, c->W0);
    fprintf(o, "  (8.8):      lambda = c_exp/(2W0) = %.4g, kappa = 10J/beta = %.4g, C_mask = v = %.4g  (r0 = 1 + 1/(8s), c_exp = 1/(64 s))\n", c->lambda, c->kappa, c->Cmask);
    fprintf(o, "  Sec 11.1:   t = %.4g, e = %.4g, w = %.4g, |MT| = %.4g\n", c->f.t, c->f.e, c->f.w, c->f.MT);
    fprintf(o, "  Prop 11.2:  sigma0 = zeta/2 = %g, alpha0 = %.4g, L_c = 1 + w log(3/(2^alpha0 - 1)) = %.4g\n", c->sigma0, c->alpha0, c->Lc);
    fprintf(o, "  (12.1):     B > 4 log 4 / (beta lambda) = %.4g  and  B > (G log C_dim + |MT|)/(19 c0) = %.4g\n", c->B121a, c->B121b);
    fprintf(o, "  (12.6):     L_c + |MT| + s_A log C_dim + (2w + e) log 2 < 85 e B   <=>   B > %.4g\n", c->B126);
    fprintf(o, "  => the decoding test contradicts the upper bound for every B >= %.4g  (Appendix A takes B = s^100 = %.4g)\n", c->Bmin, c->Bappendix);
    huge_sprint(b1, sizeof b1, huge_log(c->logN)); huge_sprint(b2, sizeof b2, huge_log(c->logmstar)); huge_sprint(b3, sizeof b3, huge_log(c->logLambda));
    fprintf(o, "  (8.1) with this B:  N = ceil(exp(J n B)) = %s labels,  m* = ceil(exp(100 n B)) = %s,  Lambda = 1 + 64 m*/zeta = %s\n", b1, b2, b3);
    fprintf(o, "  (8.8):      mask scales L- = B/(2W0) = %.4g, L+ = v L- = %.4g\n", c->Lminus, c->Lplus);
}

void paper_sizes(FILE *o, double eta, double epsA)
{
    char b[128];
    fprintf(o, "== Appendix A, Theorems A and D at the paper's own parameters ==\n");
    double logs = ceil(1e9 / eta) * log(2.0);                 /* s = 2^ceil(10^9/eta) */
    huge s = { 1, logs };
    huge_sprint(b, sizeof b, s); fprintf(o, "  Witt length s = 2^ceil(10^9/eta) = %s\n", b);
    double loglogk = 120 * logs + log(log(2.0));               /* k = 2^(s^120) */
    huge k = { 2, loglogk }; huge_sprint(b, sizeof b, k); fprintf(o, "  digit parameter k = 2^(s^120) = %s;  H_min = k^2 is of the same size\n", b);
    huge M = { 3, loglogk + log(10.0) }; huge_sprint(b, sizeof b, M); fprintf(o, "  list length M and separation Lambda: log M, log Lambda <= k^10, so M, Lambda <= %s\n", b);
    huge Z = { 3, logs + log(log(2.0)) }; huge_sprint(b, sizeof b, Z); fprintf(o, "  excluded targets Z_bad = (8 T0)^(2^s) (A.1), roughly %s\n", b);
    huge D = { 3, loglogk + log(30.0) }; huge_sprint(b, sizeof b, D); fprintf(o, "  Theorem D count: at most D(eta) = 2^(3 k^10) = %s exceptional ranges, ", b);
    huge T = { 3, 1e12 / eta }; huge_sprint(b, sizeof b, T); fprintf(o, "below exp exp exp(10^12/eta) = %s\n", b);
    long N = 1 + (long)ceil(1 / epsA);
    double x = 1e15 * N;                                       /* tow6(x) = 2^2^2^2^2^2^x */
    huge t6 = { 6, x * log(2.0) }; huge_sprint(b, sizeof b, t6);
    fprintf(o, "  Theorem A at eps = %g: N = 1 + ceil(1/eps) = %ld, threshold tow_6(10^15 N) = 2^2^2^2^2^2^(%.3g) ~ %s\n", epsA, N, x, b);
    long N2 = 1 + (long)ceil(2 / epsA);
    huge B = { 6, 1e15 * N2 * log(2.0) }; huge_sprint(b, sizeof b, B);
    fprintf(o, "  Section 13.2: the least multiplier K_eps is attained at some c <= B_eps = tow_6(10^15 (1 + ceil(2/eps))) ~ %s\n", b);
    fprintf(o, "  (the threshold comes from the companion preprint [35, Theorem A.1]; this paper proves finiteness and Theorem D directly)\n");
}
