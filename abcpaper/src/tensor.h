/* tensor.h — Sections 9–12: arithmetic tensor geometry and the distinguished position.
 *
 * The geometric tensor functional H itself is imported from the companion preprint
 * [34, Theorem A.1]; it is not computable here.  What is computed is everything the
 * paper derives from its stated rules:
 *
 * Data types
 *   pt          a point of the auxiliary plane
 *   fourpts     the configuration A, L, M, T of Section 11.1 with its lengths, the
 *               half-perimeter w, the gain e = w - |AT|, and the checks (11.1), (11.2)
 *   tensor4     a small dense tensor over F_p with one leg at each corner of [0,l] x [0,t]
 * Processes
 *   hull_width        W(S) = half the perimeter of the convex hull (Bryant–Tupper)
 *   softw             soft_w(a_j) = w log sum exp(a_j / w), the direct-sum rule
 *   rule values       wire |ab| log q (9.3), shared label W(S) log q, rank-r matrix |ab| log r
 *   fourpts_build     Section 11.1 from (C_mask, beta, lambda, J), with cancellation-free
 *                     formulas so that t ~ 1e-40 still gives e ~ t^2 correctly
 *   positions_check   the words of X_m (11.6) and the grouping of Figure 5: for each test
 *                     position j the m - 1 mismatches are exactly X_{m-1} relabelled
 *   rect_bound        Corollary 10.3: H_p(X) <= l log r_h + t log r_v from two flattening ranks */
#ifndef ABCP_TENSOR_H
#define ABCP_TENSOR_H
#include <stdint.h>
#include <stdio.h>

typedef struct { double x, y; } pt;
double dist(pt a, pt b);
double hull_width(const pt *P, int n);
double softw(double w, const double *a, int n);

typedef struct {
    double ell, G, t, Cmask, beta, lambda, J, c0;
    pt A, L, M, T;
    double AL, LM, MT, AT, AM, w, e, detour, dAL, dMT;
    int ok111a, ok111b, ok112a, ok112b, ok112c;
    double lhs111a, rhs111a;
} fourpts;
void fourpts_build(fourpts *f, double Cmask, double beta, double lambda, double J);
void fourpts_print(FILE *o, const fourpts *f);

int  positions_check(int m, FILE *o, int show);      /* 1 if the grouping identity holds */

typedef struct { int d[4]; uint32_t p; uint32_t *x; } tensor4;   /* legs: 0 = BL (0,0), 1 = BR (l,0), 2 = TL (0,t), 3 = TR (l,t) */
int  rect_bound_demo(FILE *o, double ell, double t, int q);

void tensor_report(FILE *o, double Cmask, double beta, double lambda, int m, int q);
#endif
