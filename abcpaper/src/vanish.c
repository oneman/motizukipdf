/* vanish.c — see vanish.h */
#include "vanish.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

int vanish_run(vanish_count *v, double eps, int s, uint64_t p, long T0, char *err, int errlen)
{
    memset(v, 0, sizeof *v);
    if (!(eps > 0 && eps < 0.01)) { snprintf(err, errlen, "need 0 < eps < 1/100"); return 0; }
    if (s < 2 || s > 6 || !is_prime(p)) { snprintf(err, errlen, "need 2 <= s <= 6 and p prime"); return 0; }
    long P = (long)ipow64(p, s - 1), D0 = T0 * P;
    if (T0 < 1 || D0 > 1200) { snprintf(err, errlen, "D0 = T0 p^(s-1) = %ld; keep it <= 1200 for an exact count (the lemma itself wants T0 >= s^6 = %ld)", D0, (long)ipow64(s, 6)); return 0; }
    v->eps = eps; v->s = s; v->p = p; v->T0 = T0; v->P = P; v->D0 = D0; v->m = s - 1;
    double hm = 0; for (int j = 1; j <= s - 1; j++) hm += 1.0 / j;
    v->hm = hm; v->nu = 0.5 - eps / 10; v->L = (2 * (s - 1) + 1) * v->nu / hm; v->Delta_m = 4 / hm;
    long Em = (long)floor(v->L * D0 + 1e-9); v->Emax = Em;
    long Dm = Em;                               /* positive degree <= energy */
    /* cnt[d][e]: number of positive parts (exponents of slots 1..m of one variable) with degree d and energy e */
    double *cnt = calloc((size_t)(Dm + 1) * (size_t)(Em + 1), sizeof(double));
#define C(d, e) cnt[(size_t)(d) * (size_t)(Em + 1) + (size_t)(e)]
    C(0, 0) = 1;
    for (int j = 1; j <= s - 1; j++) {
        long w = (long)ipow64(p, j), en = j * w;
        for (long d = w; d <= Dm; d++) for (long e = en; e <= Em; e++) C(d, e) += C(d - w, e - en);
    }
    /* cumulative in energy: CU[d][e] = sum_{e' <= e} C(d, e') */
    double *cu = calloc((size_t)(Dm + 1) * (size_t)(Em + 1), sizeof(double));
#define CU(d, e) cu[(size_t)(d) * (size_t)(Em + 1) + (size_t)(e)]
    for (long d = 0; d <= Dm; d++) { double acc = 0; for (long e = 0; e <= Em; e++) { acc += C(d, e); CU(d, e) = acc; } }
    /* W[dx][dy] = number of pairs of positive parts with these degrees and total energy <= Em */
    double *W = calloc((size_t)(Dm + 1) * (size_t)(Dm + 1), sizeof(double));
#define WW(a, b) W[(size_t)(a) * (size_t)(Dm + 1) + (size_t)(b)]
    for (long dx = 0; dx <= Dm; dx++) for (long ex = 0; ex <= Em; ex++) {
        double c = C(dx, ex); if (c == 0) continue;
        for (long dy = 0; dy <= Dm; dy++) WW(dx, dy) += c * CU(dy, Em - ex);
    }
    /* statistics over positive parts (uniform measure) and the grid density */
    double M = 0, s1 = 0, s4 = 0;
    for (long dx = 0; dx <= Dm; dx++) for (long ex = 0; ex <= Em; ex++) {
        double c = C(dx, ex); if (c == 0) continue;
        double zx = 0;
        /* Z_X = positive degree / D0 restricted to slots >= 1; the paper's Z_X = sum t_j / j uses degree */
        zx = (double)dx / D0;
        for (long dy = 0; dy <= Dm; dy++) {
            double w = c * CU(dy, Em - ex); if (w == 0) continue;
            M += w; s1 += w * zx; s4 += w * pow(zx - v->nu, 4);
            int gx = (int)(zx / v->L * VGRID), gy = (int)((double)dy / D0 / v->L * VGRID);
            if (gx >= VGRID) gx = VGRID - 1;
            if (gy >= VGRID) gy = VGRID - 1;
            v->grid[gx][gy] += w;
        }
    }
    v->Mplus = M; v->meanZX = s1 / M; v->m4 = pow(s4 / M, 0.25);
    /* dim V and condition (a) */
    long A = (long)ceil((0.5 - eps / 4) * D0 - 1e-9);
    double dimV = 0, ca = 0;
    for (long dx = 0; dx <= D0; dx++) for (long dy = 0; dx + dy <= D0; dy++) {
        double w = WW(dx, dy); if (w == 0) continue;
        long R = D0 - dx - dy;
        dimV += w * (double)(R + 1) * (R + 2) / 2;
        long I = A - dx - 1; if (I > R) I = R;
        if (I >= 0) ca += w * ((double)(I + 1) * (R + 1) - (double)I * (I + 1) / 2);
    }
    /* condition (b): positions with G0 exponent i below ceil(((e-1)/2 - eps e) D0), G-degree g = dx + i in
       [ceil(e(1/2 - eps/4) D0), e (D0 - dy - j)], j >= 0 free */
    double cb = 0; int emaxb = 0;
    long gmax = Dm + D0 * 64;
    double *pre = malloc(sizeof(double) * (size_t)(gmax + 2));
    for (int e = 1; e < 100000; e++) {
        double ie = ((e - 1) / 2.0 - eps * e) * D0;
        long ihi = (long)ceil(ie - 1e-9);           /* exclusive */
        if (ihi <= 0) continue;
        long glo = (long)ceil(e * (0.5 - eps / 4) * D0 - 1e-9);
        /* need some dx > glo - ihi  (dx <= Dm) */
        if (glo - ihi >= Dm) { if ((0.5 + 0.75 * eps * e) * D0 > Dm) break; else continue; }
        double ce = 0;
        long gtop = glo + Dm + ihi; if (gtop > gmax) gtop = gmax;
        for (long dy = 0; dy <= D0; dy++) {
            /* nj(g) = floor(D0 - dy - g/e) + 1 if >= 1 */
            pre[0] = 0;
            for (long g = 0; g <= gtop; g++) { long nj = (long)floor(D0 - dy - (double)g / e + 1e-12) + 1; pre[g + 1] = pre[g] + (nj > 0 ? nj : 0); }
            for (long dx = 0; dx <= Dm; dx++) {
                double w = WW(dx, dy); if (w == 0) continue;
                long g0 = dx > glo ? dx : glo, g1 = dx + ihi - 1;
                if (g1 > gtop) g1 = gtop;
                if (g1 < g0) continue;
                ce += w * (pre[g1 + 1] - pre[g0]);
            }
        }
        if (ce > 0) { cb += ce; emaxb = e; }
    }
    free(pre);
    v->dimV = dimV; v->cond_a = ca; v->cond_b = cb; v->emax_b = emaxb;
    v->frac_one = (ca + cb) / dimV; v->frac_three = 3 * v->frac_one;
    v->u = v->Delta_m / eps; v->paper_frac = (v->u + 4 * v->u * v->u + 2 * v->u * v->u * v->u) / 0.003;
    free(cnt); free(cu); free(W);
    (void)err; (void)errlen;
    return 1;
}

void vanish_print(FILE *o, const vanish_count *v)
{
    fprintf(o, "== Lemma 3.2  number of vanishing conditions ==\n");
    fprintf(o, "  eps = %g, s = %d (m = %d positive slots), p = %llu, T0 = %ld, P = p^(s-1) = %ld, D0 = T0 P = %ld\n", v->eps, v->s, v->m, (unsigned long long)v->p, v->T0, v->P, v->D0);
    fprintf(o, "  h_m = %.6f, nu = 1/2 - eps/10 = %.6f, energy bound L D0 with L = (2m+1) nu / h_m = %.6f  ->  energy <= %ld\n", v->hm, v->nu, v->L, v->Emax);
    fprintf(o, "  V = slot monomials in X0..X%d, Y0..Y%d of degree <= D0 and energy <= L D0:   dim V = %.6g\n", v->m, v->m, v->dimV);
    fprintf(o, "  positive parts (energy bound only): M+ = %.6g;  E Z_X = %.4f (paper: nu = %.4f);  ||Z_X - nu||_4 = %.4f  vs  Delta_m = 4/h_m = %.4f  (3.1)\n",
            v->Mplus, v->meanZX, v->nu, v->m4, v->Delta_m);
    fprintf(o, "  extractions in one coordinate system:  (a) X-degree >= (1/2 - eps/4) D0 : %.6g\n", v->cond_a);
    fprintf(o, "                                         (b) G0-divisibility after X = G^e : %.6g   (e up to %d)\n", v->cond_b, v->emax_b);
    fprintf(o, "  fraction of dim V:  one system %.4g,  three systems (X1,X2), (X2,X1), (X1+X2,X2): %.4g  ->  %s\n",
            v->frac_one, v->frac_three, v->frac_three < 1 ? "a nonzero f0 exists (more unknowns than equations)" : "no guarantee: more conditions than unknowns");
    fprintf(o, "  the proof's bound on the fraction per system: (u + 4u^2 + 2u^3)/0.003 with u = Delta_m/eps = %.4g:  %.4g\n", v->u, v->paper_frac);
    double need = 1e6 / v->eps;
    fprintf(o, "  Proposition 3.1 for three systems takes s >= 2^ceil(10^6/eps) = 2^%.0f, which makes the fraction < 1/100 per system;\n", ceil(need));
    fprintf(o, "  at s = %d the counts above are exact but far from that regime.\n", v->s);
}

void zero_estimate(zero_est *z, int s, double A, double delta, double T0)
{
    memset(z, 0, sizeof *z);
    if (s > 63) s = 63;
    z->s = s;
    double lA = log10(A), d = delta;
    z->A[s] = lA; z->delta[s] = d;
    for (int j = s; j >= 2; j--) {
        /* A_{j-1} = ceil(4/delta_j) (1 + floor(A_j)) A_j, delta_{j-1} = 1; stored as log10 */
        double l1 = log10(ceil(4 / z->delta[j]));
        double la = z->A[j];
        double lp = la > 15 ? la : log10(1 + floor(pow(10, la)));
        z->A[j - 1] = l1 + lp + la; z->delta[j - 1] = 1;
    }
    z->log10_A1 = z->A[1];
    z->log10_zbad_bound = z->A[1] - log10(z->delta[1]);
    z->log10_appendix = pow(2, s) * log10(8 * T0);
}
void zero_print(FILE *o, const zero_est *z)
{
    fprintf(o, "== Lemma 3.4  projection of points of high index (zero estimate) ==\n");
    fprintf(o, "  recursion (3.3): A_{j-1} = ceil(4/delta_j)(1 + floor(A_j)) A_j, delta_{j-1} = 1; the number of distinct bases is <= floor(A_1/delta_1)\n");
    for (int j = z->s; j >= 1 && j > z->s - 8; j--) fprintf(o, "    j = %2d:  A_j = 10^%.4g, delta_j = %g\n", j, z->A[j], z->delta[j]);
    if (z->s > 8) fprintf(o, "    ...\n    j =  1:  A_1 = 10^%.4g\n", z->A[1]);
    fprintf(o, "  Z_bad <= floor(A_1/delta_1) = 10^%.6g;  Appendix A (A.1): Z_bad = (8 T0)^(2^s) = 10^%.6g\n", z->log10_zbad_bound, z->log10_appendix);
}
