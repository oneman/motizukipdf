/* tensor.c — see tensor.h */
#include "tensor.h"
#include "linalg.h"
#include "nt.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

double dist(pt a, pt b) { return hypot(a.x - b.x, a.y - b.y); }
static double cross(pt o, pt a, pt b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }
static int ptcmp(const void *a, const void *b) { const pt *p = a, *q = b; if (p->x != q->x) return p->x < q->x ? -1 : 1; return (p->y > q->y) - (p->y < q->y); }
double hull_width(const pt *P0, int n)
{
    if (n <= 1) return 0;
    pt *P = malloc(sizeof(pt) * (size_t)n), *H = malloc(sizeof(pt) * (size_t)(2 * n));
    memcpy(P, P0, sizeof(pt) * (size_t)n);
    qsort(P, (size_t)n, sizeof(pt), ptcmp);
    int k = 0;
    for (int i = 0; i < n; i++) { while (k >= 2 && cross(H[k - 2], H[k - 1], P[i]) <= 0) k--; H[k++] = P[i]; }
    for (int i = n - 2, t = k + 1; i >= 0; i--) { while (k >= t && cross(H[k - 2], H[k - 1], P[i]) <= 0) k--; H[k++] = P[i]; }
    double per = 0;
    for (int i = 0; i + 1 < k; i++) per += dist(H[i], H[i + 1]);
    free(P); free(H);
    return per / 2;      /* a segment is traversed twice: half-perimeter = its length */
}
double softw(double w, const double *a, int n)
{
    double m = -INFINITY; for (int i = 0; i < n; i++) if (a[i] > m) m = a[i];
    if (w <= 0 || m == -INFINITY) return m;
    double s = 0; for (int i = 0; i < n; i++) s += exp((a[i] - m) / w);
    return m + w * log(s);
}

/* sqrt(u^2 + t^2) - u without cancellation */
static double hyp_excess(double u, double t) { return t * t / (sqrt(u * u + t * t) + u); }

void fourpts_build(fourpts *f, double Cmask, double beta, double lambda, double J)
{
    memset(f, 0, sizeof *f);
    f->Cmask = Cmask; f->beta = beta; f->lambda = lambda; f->J = J;
    f->ell = 0.01; f->G = 2 * Cmask;
    f->c0 = f->ell * beta * lambda / 100;
    f->t = f->c0 / (100 * (J + Cmask + 5));
    f->A = (pt){ -1, 0 }; f->L = (pt){ 0, f->t }; f->M = (pt){ f->ell, f->t }; f->T = (pt){ f->ell + f->G, 0 };
    double dAL = hyp_excess(1, f->t), dMT = hyp_excess(f->G, f->t), dAM = hyp_excess(1 + f->ell, f->t);
    f->AL = 1 + dAL; f->LM = f->ell; f->MT = f->G + dMT; f->AT = 1 + f->ell + f->G; f->AM = 1 + f->ell + dAM;
    f->dAL = dAL; f->dMT = dMT;
    f->e = 0.5 * (dAL + dMT);                       /* e = w - s_A = ((|AL| - 1) + (|MT| - G))/2 */
    f->w = f->AT + f->e;
    f->detour = dAL - dAM;                          /* |AL| + l - |AM| */
    f->lhs111a = dAL + Cmask * dMT; f->rhs111a = 5 * f->e;
    f->ok111a = f->lhs111a <= f->rhs111a * (1 + 1e-12);
    f->ok111b = f->detour <= f->e / 10 * (1 + 1e-12);
    f->ok112a = f->t * f->t / 6 <= f->e && f->e <= f->t * f->t / 2;
    f->ok112b = 100 * f->e <= f->c0;
    f->ok112c = f->t * (J + Cmask + 5) <= f->c0 * (1 + 1e-12);
}
void fourpts_print(FILE *o, const fourpts *f)
{
    fprintf(o, "== Section 11.1  four points in the auxiliary plane ==\n");
    fprintf(o, "  inputs: C_mask = %.6g, beta = %.6g, lambda = %.6g, J = %g\n", f->Cmask, f->beta, f->lambda, f->J);
    fprintf(o, "  l = 1/100, G = 2 C_mask = %.6g, c0 = l beta lambda / 100 = %.6g, t = c0 / (100 (J + C_mask + 5)) = %.6g\n", f->G, f->c0, f->t);
    fprintf(o, "  A = (-1, 0), L = (0, t), M = (l, t), T = (l + G, 0)\n");
    fprintf(o, "  |AT| = s_A = %.10g,  |AL| - 1 = %.6g,  |MT| - G = %.6g,  half-perimeter w = %.10g\n", f->AT, f->dAL, f->dMT, f->w);
    fprintf(o, "  gain per log m:  e = w - s_A = %.6g        (t^2/6 = %.6g, t^2/2 = %.6g)\n", f->e, f->t * f->t / 6, f->t * f->t / 2);
    fprintf(o, "  (11.1) (|AL|-1) + C_mask (|MT|-G) = %.6g <= 5e = %.6g : %s\n", f->lhs111a, f->rhs111a, f->ok111a ? "yes" : "NO");
    fprintf(o, "  (11.1) detour |AL| + l - |AM| = %.6g <= e/10 = %.6g : %s\n", f->detour, f->e / 10, f->ok111b ? "yes" : "NO");
    fprintf(o, "  (11.2) t^2/6 <= e <= t^2/2 : %s;   100 e <= c0 : %s;   t (J + C_mask + 5) <= c0 : %s\n", f->ok112a ? "yes" : "NO", f->ok112b ? "yes" : "NO", f->ok112c ? "yes" : "NO");
}

/* words of X_m: position k carries C, others U.  For test position j, removing factor j from the
   words with k != j must give the words of X_{m-1}, relabelled by the increasing bijection
   {1..m-1} -> {1..m} \ {j}. */
int positions_check(int m, FILE *o, int show)
{
    if (m < 2 || m > 64) return 0;
    char w[64][65], wm1[64][65];
    for (int k = 0; k < m; k++) { for (int i = 0; i < m; i++) w[k][i] = i == k ? 'C' : 'U'; w[k][m] = 0; }
    for (int k = 0; k < m - 1; k++) { for (int i = 0; i < m - 1; i++) wm1[k][i] = i == k ? 'C' : 'U'; wm1[k][m - 1] = 0; }
    int ok = 1;
    for (int j = 0; j < m; j++) {
        int r = 0;
        for (int k = 0; k < m; k++) {
            if (k == j) continue;
            char red[65]; int q = 0;
            for (int i = 0; i < m; i++) if (i != j) red[q++] = w[k][i];
            red[q] = 0;
            int kk = k < j ? k : k - 1;           /* increasing bijection */
            if (kk != r || strcmp(red, wm1[kk]) != 0) ok = 0;
            r++;
        }
    }
    if (show && o) {
        int mm = m < 8 ? m : 8;
        fprintf(o, "  Figure 5 for m = %d: entry (j, k) is the factor being tested (test position j, distinguished position k)\n", mm);
        fprintf(o, "        k:"); for (int k = 0; k < mm; k++) fprintf(o, " %d", k + 1); fprintf(o, "\n");
        for (int j = 0; j < mm; j++) { fprintf(o, "    j = %d:", j + 1); for (int k = 0; k < mm; k++) fprintf(o, " %c", j == k ? 'C' : 'U'); fprintf(o, "   ideal test output: %s\n", "nonzero only at k = j"); }
    }
    return ok;
}

/* small dense 4-leg tensors over F_p and their two flattening ranks */
static uint32_t *t4_new(const int *d) { return calloc((size_t)d[0] * d[1] * d[2] * d[3], sizeof(uint32_t)); }
#define T4(x, d, a, b, c, e) x[(((size_t)(a) * (d)[1] + (b)) * (d)[2] + (c)) * (d)[3] + (e)]
static void t4_ranks(const uint32_t *x, const int *d, uint32_t p, int *rh, int *rv)
{
    /* horizontal: left legs {0 (BL), 2 (TL)} vs right legs {1 (BR), 3 (TR)} */
    int R = d[0] * d[2], C = d[1] * d[3];
    uint32_t *A = malloc(sizeof(uint32_t) * (size_t)R * (size_t)C);
    for (int a = 0; a < d[0]; a++) for (int b = 0; b < d[1]; b++) for (int c = 0; c < d[2]; c++) for (int e = 0; e < d[3]; e++)
        A[(size_t)(a * d[2] + c) * C + (b * d[3] + e)] = T4(x, d, a, b, c, e);
    *rh = rank_modp(A, R, C, p); free(A);
    /* vertical: bottom legs {0, 1} vs top legs {2, 3} */
    R = d[0] * d[1]; C = d[2] * d[3];
    A = malloc(sizeof(uint32_t) * (size_t)R * (size_t)C);
    for (int a = 0; a < d[0]; a++) for (int b = 0; b < d[1]; b++) for (int c = 0; c < d[2]; c++) for (int e = 0; e < d[3]; e++)
        A[(size_t)(a * d[1] + b) * C + (c * d[3] + e)] = T4(x, d, a, b, c, e);
    *rv = rank_modp(A, R, C, p); free(A);
}
int rect_bound_demo(FILE *o, double ell, double t, int q)
{
    uint32_t p = 1000003; int d[4] = { q, q, q, q }; int rh, rv;
    pt S[4] = { { 0, 0 }, { ell, 0 }, { 0, t }, { ell, t } };
    double W = hull_width(S, 4);
    fprintf(o, "== Corollary 10.3  two matrix ranks of one tensor at the corners of [0,l] x [0,t] (l = %g, t = %g, q = %d) ==\n", ell, t, q);
    fprintf(o, "  bound H_p(X) <= l log r_h + t log r_v;  'value' is what the rules of Theorem 9.1 give for that tensor\n");
    struct { const char *name; double value; } ex[4];
    uint32_t *x;
    /* shared label D_S(q): entry 1 when all four indices agree */
    x = t4_new(d); for (int i = 0; i < q; i++) T4(x, d, i, i, i, i) = 1;
    t4_ranks(x, d, p, &rh, &rv); ex[0].name = "shared label D_S(q) on all four corners"; ex[0].value = W * log(q);
    fprintf(o, "  %-44s r_h = %3d, r_v = %3d: bound %.4f, value W(S) log q = %.4f\n", ex[0].name, rh, rv, ell * log(rh) + t * log(rv), ex[0].value);
    free(x);
    /* two horizontal wires BL-BR and TL-TR */
    x = t4_new(d); for (int i = 0; i < q; i++) for (int j = 0; j < q; j++) T4(x, d, i, i, j, j) = 1;
    t4_ranks(x, d, p, &rh, &rv);
    fprintf(o, "  %-44s r_h = %3d, r_v = %3d: bound %.4f, value 2 l log q = %.4f\n", "two horizontal wires", rh, rv, ell * log(rh) + t * log(rv), 2 * ell * log(q));
    free(x);
    /* two vertical wires BL-TL and BR-TR */
    x = t4_new(d); for (int i = 0; i < q; i++) for (int j = 0; j < q; j++) T4(x, d, i, j, i, j) = 1;
    t4_ranks(x, d, p, &rh, &rv);
    fprintf(o, "  %-44s r_h = %3d, r_v = %3d: bound %.4f, value 2 t log q = %.4f\n", "two vertical wires", rh, rv, ell * log(rh) + t * log(rv), 2 * t * log(q));
    free(x);
    /* a random tensor */
    x = t4_new(d); uint64_t seed = 3; for (size_t i = 0; i < (size_t)q * q * q * q; i++) x[i] = (uint32_t)rng_below(&seed, p);
    t4_ranks(x, d, p, &rh, &rv);
    fprintf(o, "  %-44s r_h = %3d, r_v = %3d: bound %.4f (value unknown: H is not computable)\n", "a random tensor", rh, rv, ell * log(rh) + t * log(rv));
    free(x);
    return 1;
}

void tensor_report(FILE *o, double Cmask, double beta, double lambda, int m, int q)
{
    fprintf(o, "== Section 9.1  rules of the geometric tensor functional (values from Theorem 9.1, imported from [34]) ==\n");
    pt S3[3] = { { 0, 0 }, { 3, 0 }, { 0, 4 } }, S2[2] = { { 0, 0 }, { 3, 4 } }, S1[1] = { { 1, 1 } };
    fprintf(o, "  width W(S) = half-perimeter of the convex hull: point %.3g, segment of length 5: %.3g, triangle 3-4-5: %.3g\n", hull_width(S1, 1), hull_width(S2, 2), hull_width(S3, 3));
    double z[8] = { 0 };
    fprintf(o, "  direct sum of q = %d unit scalars on the triangle: soft_W(0, ..., 0) = W log q = %.6f (= %.6f)\n", q, softw(hull_width(S3, 3), z, q), hull_width(S3, 3) * log(q));
    fprintf(o, "  wire I_q between two points: |ab| log q = %.6f for |ab| = 5;  a rank-r matrix: |ab| log r\n", 5 * log(q));
    fprintf(o, "  moving a leg of dimension q by distance d costs at most d log q;  copying a shared M-label to z costs (|az| + |zb| - |ab|) log M\n");
    double sig = 0.1, w = 3, alpha = sig / (2 * (sig + 20));
    fprintf(o, "  Proposition 9.3 loss: alpha = sigma/(2(sigma+20)) = %.6g for sigma = %g, so H(X) <= max_v H(Y_v) + w log(3/(2^alpha - 1)) = max + %.4f (w = %g)\n",
            alpha, sig, w * log(3 / (pow(2, alpha) - 1)), w);
    fprintf(o, "\n");
    fourpts f; fourpts_build(&f, Cmask, beta, lambda, 1000);
    fourpts_print(o, &f);
    fprintf(o, "\n== Section 11.3 and Figure 5  the distinguished position ==\n");
    int ok = 1; for (int mm = 2; mm <= 40; mm++) ok &= positions_check(mm, NULL, 0);
    positions_check(m, o, 1);
    fprintf(o, "  for every m <= 40: at each test position j, removing factor j from the m - 1 mismatched words gives X_{m-1} relabelled: %s\n", ok ? "ok" : "FAIL");
    fprintf(o, "  so the m^2 (test, position) pairs reduce to 2m error terms; estimating positions separately would add w log m = %.4g log m,\n", f.w);
    fprintf(o, "  more than the gain e log m = %.4g log m that the test can produce\n\n", f.e);
    rect_bound_demo(o, 0.01, 0.002, q < 2 ? 2 : (q > 6 ? 6 : q));
}
