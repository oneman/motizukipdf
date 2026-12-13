/* abcview — an XCB window (drawn with cairo) that shows the stages of OpenAI's
 * "The abc conjecture" (11 Dec 2026) as computed by the abcp library.
 *
 *   abcview                          open the window; keys 1..9, 0 pick a view, arrows or
 *                                    space step through them, r re-rolls random data, q quits
 *   abcview --png FILE [--view K] [--scale S]     render one view headless (no X server)
 *   abcview --all DIR [--scale S]                 render every view to DIR/view-K.png
 *
 * Every number on screen is computed by the same functions as `abcp`; the views that
 * concern imported results (the tensor functional of Theorem 9.1) say so on the page. */
#define _POSIX_C_SOURCE 200809L
#include <xcb/xcb.h>
#include <cairo.h>
#include <cairo-xcb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "bn.h"
#include "nt.h"
#include "triple.h"
#include "witt.h"
#include "vanish.h"
#include "polar.h"
#include "unitri.h"
#include "transport.h"
#include "tensor.h"
#include "params.h"
#include "status.h"
#include "saving.h"

#define PI 3.14159265358979323846
#define CW 1280.0
#define CH 800.0

/* ---------------- palette and text ---------------- */
enum { BG = 0xfbfaf6, INK = 0x1f2328, MUTED = 0x6b7280, RULE = 0xd9dce1, PALE = 0xf1f2f4,
       BLUE = 0x2563eb, ORANGE = 0xea580c, GREEN = 0x15803d, RED = 0xdc2626, TEAL = 0x0f766e, PURPLE = 0x7c3aed, GOLD = 0xb45309 };
static void col(cairo_t *cr, unsigned c) { cairo_set_source_rgb(cr, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0); }
static void cola(cairo_t *cr, unsigned c, double a) { cairo_set_source_rgba(cr, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, a); }
static void font(cairo_t *cr, double size, int bold, int mono)
{
    cairo_select_font_face(cr, mono ? "DejaVu Sans Mono" : "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
}
/* align: 0 left, 1 centre, 2 right */
static double txt(cairo_t *cr, double x, double y, double size, int bold, int align, const char *fmt, ...)
{
    char buf[2048]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    font(cr, size, bold, 0);
    cairo_text_extents_t te; cairo_text_extents(cr, buf, &te);
    double dx = align == 0 ? 0 : align == 1 ? -te.x_advance / 2 : -te.x_advance;
    cairo_move_to(cr, x + dx, y); cairo_show_text(cr, buf);
    return te.x_advance;
}
static void mono(cairo_t *cr, double x, double y, double size, const char *fmt, ...)
{
    char buf[2048]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    font(cr, size, 0, 1); cairo_move_to(cr, x, y); cairo_show_text(cr, buf);
}
/* wrapped paragraph; returns the y after the last line */
static double para(cairo_t *cr, double x, double y, double w, double size, const char *s)
{
    font(cr, size, 0, 0);
    char line[1400] = "", word[256];
    const char *p = s;
    double lh = size * 1.38;
    while (*p) {
        int n = 0;
        while (*p == ' ') p++;
        if (*p == '\n') { cairo_move_to(cr, x, y); cairo_show_text(cr, line); y += lh; line[0] = 0; p++; continue; }
        while (*p && *p != ' ' && *p != '\n' && n < 255) word[n++] = *p++;
        word[n] = 0;
        if (!n) break;
        char trial[1300]; snprintf(trial, sizeof trial, "%s%s%s", line, line[0] ? " " : "", word);
        cairo_text_extents_t te; cairo_text_extents(cr, trial, &te);
        if (te.x_advance > w && line[0]) { cairo_move_to(cr, x, y); cairo_show_text(cr, line); y += lh; snprintf(line, sizeof line, "%s", word); }
        else snprintf(line, sizeof line, "%s", trial);
    }
    if (line[0]) { cairo_move_to(cr, x, y); cairo_show_text(cr, line); y += lh; }
    return y;
}
static void rect(cairo_t *cr, double x, double y, double w, double h, unsigned fill, unsigned stroke)
{
    cairo_rectangle(cr, x, y, w, h);
    if (fill != 0xffffffffu) { col(cr, fill); cairo_fill_preserve(cr); }
    if (stroke != 0xffffffffu) { col(cr, stroke); cairo_set_line_width(cr, 1); cairo_stroke(cr); } else cairo_new_path(cr);
}
static void line(cairo_t *cr, double x0, double y0, double x1, double y1, unsigned c, double w, int dashed)
{
    col(cr, c); cairo_set_line_width(cr, w);
    if (dashed) { double d[2] = { 6, 4 }; cairo_set_dash(cr, d, 2, 0); }
    cairo_move_to(cr, x0, y0); cairo_line_to(cr, x1, y1); cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
}
static void dot(cairo_t *cr, double x, double y, double r, unsigned c) { col(cr, c); cairo_arc(cr, x, y, r, 0, 2 * PI); cairo_fill(cr); }

/* ---------------- shared state ---------------- */
static uint64_t g_seed = 2026121111ULL;
static uint64_t g_N = 200000;
static double g_eta = 0.3;

/* ======================= views ======================= */
typedef void (*viewfn)(cairo_t *);
static void v_triples(cairo_t *), v_probes(cairo_t *), v_witt(cairo_t *), v_vanish(cairo_t *), v_signs(cairo_t *),
            v_unitri(cairo_t *), v_hermite(cairo_t *), v_points(cairo_t *), v_ladder(cairo_t *), v_status(cairo_t *),
            v_sweep(cairo_t *), v_margin(cairo_t *), v_cross(cairo_t *);
static const struct { const char *sect, *title; viewfn fn; } VIEWS[] = {
    { "Sections 1.3, 13.1", "Triples a + b = c and the ranges I_j of Theorem D", v_triples },
    { "Section 4", "E-grouping, integral probes and the local saving (2.1)", v_probes },
    { "Section 2", "Witt vectors: W_3(F_2) is Z/8, read in slots", v_witt },
    { "Section 3, Lemma 3.2", "Where the slot monomials of V sit", v_vanish },
    { "Section 5", "BCH sign matrix and Koszul freeness", v_signs },
    { "Section 6, Lemma 6.1", "Unitriangular normal form g = N(g) h", v_unitri },
    { "Section 7.3, Lemma 7.3", "Hermite transport R_t = Phi tau_t Phi^-1", v_hermite },
    { "Sections 11-12", "Four points, the distinguished position and Figure 5", v_points },
    { "Sections 8, 12, Appendix A", "How large every constant is", v_ladder },
    { "abcp status", "What is computed and what is only described", v_status },
    { "Section 4.3, (2.1): abcp sweep", "The local saving at real triples: it fails at every one tested", v_sweep },
    { "Section 4.3, (2.1): abcp saving", "The margin over E and the base b, and what it is made of", v_margin },
    { "Sections 4.1-4.3: abcp saving", "Where the saving starts: the same shape scaled up", v_cross },
};
#define NVIEWS ((int)(sizeof VIEWS / sizeof VIEWS[0]))

static void frame(cairo_t *cr, int k)
{
    col(cr, BG); cairo_paint(cr);
    col(cr, INK); txt(cr, 40, 52, 26, 1, 0, "%s", VIEWS[k].title);
    col(cr, MUTED); txt(cr, 40, 78, 14, 0, 0, "%s  ·  OpenAI, \"The abc conjecture\", 11 Dec 2026", VIEWS[k].sect);
    txt(cr, CW - 40, 52, 14, 0, 2, "view %d of %d", k + 1, NVIEWS);
    line(cr, 40, 92, CW - 40, 92, RULE, 1, 0);
    col(cr, MUTED);
    txt(cr, 40, CH - 18, 12, 0, 0, "abcview · keys 1-9, 0, s, m, l choose a view · arrows or space step · r re-rolls · t next record triple · q quits");
    txt(cr, CW - 40, CH - 18, 12, 0, 2, "computed by the abcp library (abcpaper/src)");
}

/* ---- 1. triples ---- */
static hit *T_hits; static long T_n = -1, T_h1;
static void v_triples(cairo_t *cr)
{
    if (T_n < 0) { T_hits = malloc(sizeof(hit) * 20000); T_n = abc_search(g_N, 1.0, T_hits, 20000, &T_h1); if (T_n > 20000) T_n = 20000; }
    double x0 = 90, y0 = 120, w = 800, h = 560;
    double lmax = log10((double)g_N), qmin = 1.0, qmax = 1.62;
    #define PX(lc) (x0 + (lc) / lmax * w)
    #define PY(q) (y0 + h - ((q) - qmin) / (qmax - qmin) * h)
    /* ranges I_j */
    for (int j = 0; j <= 5; j++) {
        double a = pow(2, j) * log10(2.0), b = pow(2, j + 1) * log10(2.0);
        if (a > lmax) break;
        if (b > lmax) b = lmax;
        rect(cr, PX(a), y0, PX(b) - PX(a), h, j % 2 ? 0xf3f4f6 : 0xfbfaf6, 0xffffffffu);
        col(cr, MUTED); txt(cr, (PX(a) + PX(b)) / 2, y0 + 18, 13, 1, 1, "I_%d", j);
    }
    rect(cr, x0, y0, w, h, 0xffffffffu, RULE);
    for (double q = 1.0; q <= qmax + 1e-9; q += 0.1) { line(cr, x0 - 4, PY(q), x0, PY(q), MUTED, 1, 0); col(cr, MUTED); txt(cr, x0 - 8, PY(q) + 4, 12, 0, 2, "%.1f", q); }
    for (int e = 0; e <= (int)lmax; e++) { line(cr, PX(e), y0 + h, PX(e), y0 + h + 4, MUTED, 1, 0); col(cr, MUTED); txt(cr, PX(e), y0 + h + 18, 12, 0, 1, "10^%d", e); }
    col(cr, INK); txt(cr, x0 + w / 2, y0 + h + 40, 13, 0, 1, "c (log scale)");
    cairo_save(cr); cairo_translate(cr, x0 - 48, y0 + h / 2); cairo_rotate(cr, -PI / 2); col(cr, INK); txt(cr, 0, 0, 13, 0, 1, "quality q = log c / log rad(abc)"); cairo_restore(cr);
    double qe = 1 / (1 - g_eta);
    line(cr, x0, PY(qe), x0 + w, PY(qe), ORANGE, 1.5, 1);
    col(cr, ORANGE); txt(cr, x0 + 8, PY(qe) + 16, 12, 0, 0, "q = 1/(1 - eta) for eta = %.2g: above this line R <= (1 - eta) H", g_eta);
    long nexc = 0;
    for (long i = 0; i < T_n; i++) {
        double lc = log10((double)T_hits[i].c), q = T_hits[i].q;
        int ex = q >= qe;
        nexc += ex;
        dot(cr, PX(lc), PY(q), ex ? 3.6 : 2.2, ex ? ORANGE : 0x60a5fa);
    }
    /* label the three best */
    hit best[3] = { { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } };
    for (long i = 0; i < T_n; i++) for (int k = 0; k < 3; k++) if (T_hits[i].q > best[k].q) { for (int m = 2; m > k; m--) best[m] = best[m - 1]; best[k] = T_hits[i]; break; }
    for (int k = 0; k < 3; k++) {
        if (!best[k].c) continue;
        double X = PX(log10((double)best[k].c)), Y = PY(best[k].q);
        int left = X > x0 + 0.55 * w;
        col(cr, INK); txt(cr, left ? X - 9 : X + 9, Y + 4, 12, 0, left ? 2 : 0, "%llu + %llu = %llu  (q = %.4f)", (unsigned long long)best[k].a, (unsigned long long)best[k].b, (unsigned long long)best[k].c, best[k].q);
    }
    /* census panel */
    double px = 930, py = 130;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "Census for c <= %llu", (unsigned long long)g_N);
    py += 28; col(cr, INK);
    py = para(cr, px, py, 310, 13, "Every coprime a + b = c with rad(abc) < c is a dot (an \"abc hit\").");
    py += 6;
    txt(cr, px, py, 13, 0, 0, "abc hits: %ld", T_h1); py += 20;
    txt(cr, px, py, 13, 0, 0, "exceptional at eta = %.2g: %ld", g_eta, nexc); py += 30;
    col(cr, INK); txt(cr, px, py, 14, 1, 0, "exceptional ranges j"); py += 22;
    for (int j = 0; j <= 5; j++) {
        double lo = pow(2, pow(2, j)), hi = pow(2, pow(2, j + 1));
        if (lo > (double)g_N) break;
        long cnt = 0; for (long i = 0; i < T_n; i++) if ((double)T_hits[i].c >= lo && (double)T_hits[i].c < hi && T_hits[i].q >= qe) cnt++;
        col(cr, cnt ? ORANGE : MUTED);
        txt(cr, px, py, 13, cnt != 0, 0, "j = %d:  %s%s", j, cnt ? "exceptional" : "not exceptional", hi > (double)g_N ? " (so far)" : ""); py += 20;
    }
    py += 16; col(cr, MUTED);
    py = para(cr, px, py, 310, 12.5,
              "Theorem D: for each 0 < eta < 1 the number of exceptional j is at most exp exp exp(C/eta) with C = 10^12. "
              "The intervals I_j = [2^(2^j), 2^(2^(j+1))) are dyadic in log c / log 2. A search can list exceptional j; it cannot test the bound, "
              "and the proof gives no bound on the largest exceptional j.");
    #undef PX
    #undef PY
}

/* ---- 2. probes ---- */
static int P_ready; static triple P_t1, P_t2; static probe_run P_r1, P_r2;
static void probes_init(void)
{
    if (P_ready) return;
    char err[256];
    triple_init(&P_t1); triple_parse(&P_t1, "2", "6436341", NULL, err, sizeof err);
    probe_init(&P_r1); probe_build(&P_r1, &P_t1, 0.1, 0.5, 0, 3, 4, 0, err, sizeof err);
    triple_init(&P_t2); P_t2.nonsum = 1; triple_parse(&P_t2, "1", "2^1000000000000000", "3^630929753571457", err, sizeof err);
    probe_init(&P_r2); probe_build(&P_r2, &P_t2, 0.3, 0, 0, 170000000000L, 100000, 0, err, sizeof err);
    P_ready = 1;
}
static void waterfall(cairo_t *cr, double x, double y, double w, double h, const triple *t, const probe_run *p, const char *title)
{
    double H = t->H, T = p->T;
    double vals[40]; char labels[40][24]; int n = 0;
    double mi = INFINITY; for (int l = 0; l < 3; l++) if (p->inf_hi[l] < mi) mi = p->inf_hi[l];
    vals[n] = mi / T / H; snprintf(labels[n], 24, "inf"); n++;
    for (int i = 0; i < p->nprimes && n < 38; i++) { vals[n] = -p->pv[i] * log((double)p->pr[i]) / T / H; snprintf(labels[n], 24, "p = %llu", (unsigned long long)p->pr[i]); n++; }
    double total = p->total_hi / T / H, target = p->target / T / H;
    double lo = 0, hi = 0, cum = 0;
    for (int i = 0; i < n; i++) { cum += vals[i]; if (cum < lo) lo = cum; if (cum > hi) hi = cum; }
    if (target < lo) lo = target;
    if (total < lo) lo = total;
    if (total > hi) hi = total;
    double pad = (hi - lo) * 0.12; lo -= pad; hi += pad;
    #define WY(v) (y + h - ((v) - lo) / (hi - lo) * h)
    rect(cr, x, y, w, h, 0xffffff, RULE);
    line(cr, x, WY(0), x + w, WY(0), MUTED, 1, 0);
    col(cr, INK); txt(cr, x, y - 12, 15, 1, 0, "%s", title);
    int bars = n + 1; double bw = w / (bars + 1);
    cum = 0;
    for (int i = 0; i < n; i++) {
        double a = cum, b = cum + vals[i];
        double bx = x + bw * (i + 0.5) + bw * 0.15;
        rect(cr, bx, WY(a > b ? a : b), bw * 0.7, fabs(WY(a) - WY(b)) < 1.5 ? 1.5 : fabs(WY(a) - WY(b)), vals[i] > 0 ? 0xfca5a5 : 0x86efac, vals[i] > 0 ? RED : GREEN);
        col(cr, INK); txt(cr, bx + bw * 0.35, y + h + 16, 11.5, 0, 1, "%s", labels[i]);
        col(cr, MUTED); txt(cr, bx + bw * 0.35, WY(a > b ? a : b) - 5, 11, 0, 1, "%+.3f", vals[i]);
        cum = b;
    }
    double bx = x + bw * (n + 0.5) + bw * 0.15;
    int holds = p->total_hi <= p->target;
    rect(cr, bx, WY(total > 0 ? total : 0), bw * 0.7, fabs(WY(total) - WY(0)), holds ? 0x93c5fd : 0xfdba74, holds ? BLUE : ORANGE);
    col(cr, INK); txt(cr, bx + bw * 0.35, y + h + 16, 11.5, 1, 1, "total");
    col(cr, MUTED); txt(cr, bx + bw * 0.35, WY(total > 0 ? total : 0) - 5, 11, 0, 1, "%+.3f", total);
    line(cr, x, WY(target), x + w, WY(target), PURPLE, 1.5, 1);
    col(cr, PURPLE); txt(cr, x + 6, WY(target) + 15, 11.5, 0, 0, "needed: <= -zeta H, zeta = eta/4  (%.4f)", target);
    col(cr, holds ? GREEN : RED);
    txt(cr, x + w, y - 12, 14, 1, 2, holds ? "local saving holds" : "local saving fails");
    #undef WY
}
static void v_probes(cairo_t *cr)
{
    probes_init();
    double x = 40, y = 112;
    col(cr, INK); txt(cr, x, y + 10, 15, 1, 0, "E-grouping (4.3) of 2 + 3^10·109 = 23^5 with E = %d", P_r1.E);
    y += 26;
    const char *nm[3] = { "a", "b", "c" };
    double cw = 96, chh = 26;
    for (int e = 1; e <= P_r1.E; e++) { col(cr, MUTED); txt(cr, x + 40 + (e - 0.5) * cw, y + 12, 12, 0, 1, "e = %d", e); }
    for (int l = 0; l < 3; l++) {
        double yy = y + 20 + l * chh;
        col(cr, INK); txt(cr, x + 10, yy + 18, 13, 1, 0, "%s", nm[l]);
        for (int e = 1; e <= P_r1.E; e++) {
            char b[64]; bn_sprint(b, sizeof b, &P_r1.G[l][e], 12);
            int one = bn_cmp_i64(&P_r1.G[l][e], 1) == 0;
            rect(cr, x + 40 + (e - 1) * cw + 2, yy + 2, cw - 4, chh - 4, one ? PALE : 0xdbeafe, RULE);
            col(cr, one ? MUTED : INK); txt(cr, x + 40 + (e - 0.5) * cw, yy + 18, 12.5, !one, 1, "%s", b);
        }
    }
    col(cr, MUTED);
    para(cr, x + 40 + P_r1.E * cw + 24, y + 18, CW - 40 - (x + 40 + P_r1.E * cw + 24), 12.5,
         "Each A_l is written prod_e G_{l,e}^e: a prime p^m goes to G_{l,E} with exponent floor(m/E) and one copy to G_{l, m mod E}. "
         "Digits of the G_{l,e} in base b = ceil(c^(1/k)) give the coordinates z; the probes S_l have entries [u^J] h_l(z+u)(z+u)^I.");
    y += 20 + 3 * chh + 40;
    double ww = (CW - 80 - 40) / 2, hh = CH - y - 165;
    char t1[160], t2[160];
    snprintf(t1, sizeof t1, "2 + 3^10·109 = 23^5: eta %.2g, eps %.2g, k %ld, T %d", P_r1.eta, P_r1.eps, P_r1.k, P_r1.T);
    snprintf(t2, sizeof t2, "paper's regime: eps = eta/1000, E = %d, k = 1.7e11", P_r2.E);
    waterfall(cr, 40, y + 10, ww, hh, &P_t1, &P_r1, t1);
    waterfall(cr, 80 + ww, y + 10, ww, hh, &P_t2, &P_r2, t2);
    col(cr, MUTED);
    para(cr, 40, CH - 84, CW - 80, 12.5,
         "Bars: log of the local norm of the probe at each place, divided by T and by H = log c; the infinite place costs, the primes of abc save. "
         "The proof needs the sum of the local minima to be at most -zeta H (2.1). At a real triple and feasible k the saving fails; "
         "with the hypotheses of Section 4.1 (H much larger than k U0) the same code shows it holds, as the paper's bounds (4.7) predict.");
}

/* ---- 3. Witt ---- */
static char W_sum[3][400], W_prod[3][600]; static int W_ready;
static void witt_init(void)
{
    if (W_ready) return;
    int s = 3; uint64_t p = 2;
    int slot[W_MAXV]; for (int j = 0; j < s; j++) { slot[j] = j; slot[s + j] = j; }
    wvec X, Y, S, P; wvec_init(&X, s, 2 * s, p, slot, -1); wvec_init(&Y, s, 2 * s, p, slot, -1); wvec_init(&S, s, 2 * s, p, slot, -1); wvec_init(&P, s, 2 * s, p, slot, -1);
    for (int j = 0; j < s; j++) { wpoly_set_var(&X.x[j], j, 1); wpoly_set_var(&Y.x[j], s + j, 1); }
    wvec_add(&S, &X, &Y); wvec_mul(&P, &X, &Y);
    const char *nm[] = { "x0", "x1", "x2", "y0", "y1", "y2" };
    for (int j = 0; j < s; j++) {
        char *buf; size_t len; FILE *f = open_memstream(&buf, &len); wpoly_print(f, &S.x[j], nm, 12); fclose(f); snprintf(W_sum[j], sizeof W_sum[j], "%s", buf); free(buf);
        f = open_memstream(&buf, &len); wpoly_print(f, &P.x[j], nm, 9); fclose(f); snprintf(W_prod[j], sizeof W_prod[j], "%s", buf); free(buf);
    }
    wvec_clear(&X); wvec_clear(&Y); wvec_clear(&S); wvec_clear(&P);
    W_ready = 1;
}
static void wgrid(cairo_t *cr, double x, double y, double cs, int mul, int j)
{
    uint64_t p = 2; int s = 3, m = 8;
    for (int a = 0; a < m; a++) for (int b = 0; b < m; b++) {
        uint64_t v = mul ? (uint64_t)(a * b) % m : (uint64_t)(a + b) % m, sl[W_MAXS];
        witt_int_to_slots(v, p, s, sl);
        rect(cr, x + b * cs, y + a * cs, cs - 1, cs - 1, sl[j] ? (mul ? 0x7c3aed : 0x2563eb) : 0xeef0f3, 0xffffffffu);
    }
    col(cr, MUTED);
    for (int a = 0; a < m; a++) { txt(cr, x - 6, y + a * cs + cs * 0.7, 10.5, 0, 2, "%d", a); txt(cr, x + a * cs + cs / 2, y - 5, 10.5, 0, 1, "%d", a); }
}
static void v_witt(cairo_t *cr)
{
    witt_init();
    double x = 70, y = 140, cs = 22, gap = 60;
    col(cr, INK);
    para(cr, 40, 116, CW - 80, 13,
         "An integer x mod 8 is the Witt vector (x0, x1, x2) over F_2 with x = [x0] + 2[x1] + 4[x2]. Each grid is one slot of x + y (top) or x y (bottom), "
         "rows x, columns y, filled where the slot is 1. Slot j of a sum is a polynomial of weight 2^j in the slots (Lemma 2.2): the carries.");
    y += 40;
    for (int j = 0; j < 3; j++) {
        double gx = x + j * (8 * cs + gap);
        col(cr, INK); txt(cr, gx, y - 20, 13.5, 1, 0, "slot %d of x + y", j);
        wgrid(cr, gx, y, cs, 0, j);
        col(cr, INK); txt(cr, gx, y + 8 * cs + 42 - 20, 13.5, 1, 0, "slot %d of x y", j);
        wgrid(cr, gx, y + 8 * cs + 42, cs, 1, j);
        (void)gap;
    }
    double fx = x + 3 * (8 * cs + gap) - 10, fy = y;
    col(cr, INK); txt(cr, fx, fy - 20, 14, 1, 0, "ring laws by slot (from the ghost components)");
    for (int j = 0; j < 3; j++) {
        col(cr, BLUE); mono(cr, fx, fy + 6 + j * 44, 12.5, "(x+y)_%d =", j);
        col(cr, INK); para(cr, fx + 96, fy + 6 + j * 44, CW - 40 - fx - 96, 12, W_sum[j]);
    }
    fy += 3 * 44 + 30;
    for (int j = 0; j < 3; j++) {
        col(cr, PURPLE); mono(cr, fx, fy + 6 + j * 52, 12.5, "(x y)_%d =", j);
        col(cr, INK); para(cr, fx + 96, fy + 6 + j * 52, CW - 40 - fx - 96, 12, W_prod[j]);
    }
    fy += 3 * 52 + 24;
    col(cr, MUTED);
    para(cr, fx, fy, CW - 40 - fx, 12.5,
         "The certificate G of Theorem 2.1 is a polynomial in such slots mod p. Its Witt jet at z keeps the terms of weight <= D in the increment, "
         "slot j of the increment having weight p^j and energy j p^j. `abcp witt` prints jets; `abcp witt --selftest` checks these laws for seven (p, s).");
}

/* ---- 4. vanish ---- */
static vanish_count V_v; static int V_ready;
static void v_vanish(cairo_t *cr)
{
    if (!V_ready) { char err[256]; vanish_run(&V_v, 0.009, 3, 2, 120, err, sizeof err); V_ready = 1; }
    double x0 = 90, y0 = 130, sz = 560;
    double mx = 0; for (int i = 0; i < VGRID; i++) for (int j = 0; j < VGRID; j++) if (V_v.grid[i][j] > mx) mx = V_v.grid[i][j];
    double cs = sz / VGRID;
    for (int i = 0; i < VGRID; i++) for (int j = 0; j < VGRID; j++) {
        double v = V_v.grid[i][j];
        if (v <= 0) { rect(cr, x0 + i * cs, y0 + sz - (j + 1) * cs, cs, cs, 0xf7f7f5, 0xffffffffu); continue; }
        double t = log(v) / log(mx); if (t < 0) t = 0;
        double r = 1 - t * 0.85, g = 1 - t * 0.62, b = 1 - t * 0.1;
        cairo_set_source_rgb(cr, r, g, b); cairo_rectangle(cr, x0 + i * cs, y0 + sz - (j + 1) * cs, cs, cs); cairo_fill(cr);
    }
    rect(cr, x0, y0, sz, sz, 0xffffffffu, RULE);
    double L = V_v.L;
    for (int k = 0; k <= 4; k++) {
        double v = L * k / 4;
        col(cr, MUTED); txt(cr, x0 + sz * k / 4, y0 + sz + 18, 12, 0, 1, "%.2f", v); txt(cr, x0 - 8, y0 + sz - sz * k / 4 + 4, 12, 0, 2, "%.2f", v);
    }
    col(cr, INK); txt(cr, x0 + sz / 2, y0 + sz + 40, 13, 0, 1, "Z_X = degree of the positive slots of X / D0");
    cairo_save(cr); cairo_translate(cr, x0 - 52, y0 + sz / 2); cairo_rotate(cr, -PI / 2); txt(cr, 0, 0, 13, 0, 1, "Z_Y"); cairo_restore(cr);
    double nx = x0 + V_v.nu / L * sz, ax = x0 + V_v.meanZX / L * sz;
    line(cr, nx, y0, nx, y0 + sz, ORANGE, 1.5, 1);
    line(cr, ax, y0, ax, y0 + sz, BLUE, 1.5, 0);
    col(cr, ORANGE); txt(cr, nx + 4, y0 + 16, 12, 0, 0, "nu = 1/2 - eps/10");
    col(cr, BLUE); txt(cr, ax + 4, y0 + 32, 12, 0, 0, "mean of Z_X = %.4f", V_v.meanZX);
    double px = 720, py = 132;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "eps = %g, s = %d, p = %llu, T0 = %ld, D0 = %ld", V_v.eps, V_v.s, (unsigned long long)V_v.p, V_v.T0, V_v.D0);
    py += 28;
    py = para(cr, px, py, 520, 13,
              "V is spanned by slot monomials in two Witt variables X, Y of degree <= D0 = T0 P and energy <= L D0. "
              "The shading is the number of pairs of positive parts (slots 1..s-1) at each (Z_X, Z_Y), log scale. "
              "Lemma 3.2 counts how many coefficient extractions conditions (a) and (b) take in one coordinate system.");
    py += 12;
    struct { const char *k; char v[64]; } rows[7];
    snprintf(rows[0].v, 64, "%.6g", V_v.dimV); rows[0].k = "dim V";
    snprintf(rows[1].v, 64, "%.6g", V_v.cond_a); rows[1].k = "extractions for (a)";
    snprintf(rows[2].v, 64, "%.6g  (e <= %d)", V_v.cond_b, V_v.emax_b); rows[2].k = "extractions for (b)";
    snprintf(rows[3].v, 64, "%.4g", V_v.frac_one); rows[3].k = "(a + b) / dim V, one system";
    snprintf(rows[4].v, 64, "%.4g", V_v.frac_three); rows[4].k = "three systems";
    snprintf(rows[5].v, 64, "%.4f  vs  Delta_m = %.4f", V_v.m4, V_v.Delta_m); rows[5].k = "||Z_X - nu||_4  (3.1)";
    snprintf(rows[6].v, 64, "2^%.0f", ceil(1e6 / V_v.eps)); rows[6].k = "s needed by Prop. 3.1";
    for (int i = 0; i < 7; i++) { col(cr, MUTED); txt(cr, px, py, 13, 0, 0, "%s", rows[i].k); col(cr, INK); txt(cr, px + 240, py, 13, 1, 0, "%s", rows[i].v); py += 22; }
    py += 10;
    col(cr, V_v.frac_three < 0.01 ? GREEN : RED);
    py = para(cr, px, py, 520, 13, V_v.frac_three < 0.01 ? "fewer than dim V / 100 conditions: the lemma's conclusion holds here"
              : "more conditions than unknowns at this small s: the counts are exact, but the lemma's regime (s >= 2^ceil(10^6/eps)) is out of reach, as the paper's choice of s says");
}

/* ---- 5. signs ---- */
static signmat S_m; static koszul_res S_k; static signcheck S_c; static int S_ready;
static void v_signs(cairo_t *cr)
{
    if (!S_ready) {
        char err[256]; signmat_build(&S_m, 8, 8, 1, err, sizeof err); signmat_check(&S_m, &S_c, 0.05);
        signmat K; signmat_build(&K, 4, 4, 1, err, sizeof err);
        koszul_freeness(&K, 2, 1000003, 4, 20000, 1e-4, &S_k, err, sizeof err); signmat_clear(&K);
        S_ready = 1;
    }
    double x0 = 60, y0 = 130, cs = 8.2;
    col(cr, INK); txt(cr, x0, y0 - 10, 14, 1, 0, "A (%d x %d)", S_m.n, S_m.f);
    for (int i = 0; i < S_m.n; i++) for (int j = 0; j < S_m.f; j++)
        rect(cr, x0 + j * cs * 3.2, y0 + i * cs, cs * 3.2 - 1, cs - 1, S_m.a[i * S_m.f + j] > 0 ? 0xe5e7eb : 0x1f2937, 0xffffffffu);
    col(cr, MUTED); txt(cr, x0, y0 + S_m.n * cs + 18, 12, 0, 0, "entry (-1)^Tr(u x + w x^3)");
    txt(cr, x0, y0 + S_m.n * cs + 34, 12, 0, 0, "rows (u, w) in F_8^2, columns x in F_8");
    double px = 360, py = 130;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "Lemma 5.2: moment conditions (5.1), checked exactly");
    py += 26;
    py = para(cr, px, py, 840, 13,
              "The columns come from the binary BCH sample space: every 4 columns are independent, so A^T A = n I and every 4-wise column product "
              "vanishes unless the indices pair up. Hence sum_i (a_i v)^4 <= 3 n |v|^4: random signs without randomness.");
    col(cr, S_c.ok2 ? GREEN : RED); txt(cr, px, py + 4, 13, 1, 0, "A^T A = n I: %s", S_c.ok2 ? "yes" : "no");
    col(cr, S_c.ok4 ? GREEN : RED); txt(cr, px + 220, py + 4, 13, 1, 0, "4-wise products: %s (%ld multisets)", S_c.ok4 ? "as required" : "no", S_c.tuples);
    py += 50;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "Lemma 5.4: is S = F_p[x_1..x_n]/(x_i^q) free over F_p[t_1..t_f]?");
    py += 26;
    py = para(cr, px, py, 840, 13,
              "t_j acts by E_j = sum_i a_ij x_i (here n = 16 rows of a 4-column sign matrix, q = 2). S is free through degree D exactly when "
              "dim (S/E)_d = [z^d] (1 - z)^f H_S(z) for d <= D. Bars: measured (dark) and the free prediction (outline).");
    double bx = px + 20, by = py + 230, bh = 210, bw = 46;
    double mxv = 1; for (int d = 0; d <= S_k.tested; d++) { if (S_k.dimQ[d] > mxv) mxv = S_k.dimQ[d]; if (S_k.hilb[d] > mxv) mxv = S_k.hilb[d]; }
    line(cr, bx - 10, by, bx + (S_k.tested + 1) * (bw + 30), by, MUTED, 1, 0);
    for (int d = 0; d <= S_k.tested; d++) {
        double X = bx + d * (bw + 30);
        double h1 = S_k.dimQ[d] / mxv * bh, h2 = S_k.hilb[d] / mxv * bh;
        int ok = S_k.dimQ[d] == S_k.hilb[d];
        rect(cr, X, by - h1, bw * 0.55, h1, ok ? TEAL : ORANGE, 0xffffffffu);
        cairo_rectangle(cr, X + bw * 0.55, by - (h2 > 0 ? h2 : 0), bw * 0.45, h2 > 0 ? h2 : 0); col(cr, MUTED); cairo_set_line_width(cr, 1); cairo_stroke(cr);
        col(cr, INK); txt(cr, X + bw / 2, by + 16, 12, 0, 1, "d = %d", d);
        col(cr, ok ? MUTED : ORANGE); txt(cr, X + bw / 2, by - (h1 > h2 ? h1 : h2) - 6, 11.5, !ok, 1, "%ld / %ld", S_k.dimQ[d], S_k.hilb[d]);
    }
    py = by + 46;
    col(cr, INK); txt(cr, px, py, 13, 1, 0, "free through degree %d of %d tested; the lemma promises floor(c n q) = %d with c = 10^-4", S_k.free_through, S_k.tested, S_k.paper_D);
    col(cr, MUTED); para(cr, px, py + 24, 840, 12.5, "At n = 16 the lemma's guarantee is empty; the test shows how far freeness actually goes for this matrix.");
}

/* ---- 6. unitriangular ---- */
static void utdraw(cairo_t *cr, const utmat *g, double x, double y, double cs, const char *name, int part)
{
    col(cr, INK); txt(cr, x, y - 12, 15, 1, 0, "%s", name);
    for (int i = 0; i < g->n; i++) for (int j = 0; j < g->n; j++) {
        double X = x + j * cs, Y = y + i * cs;
        if (j < i) { rect(cr, X, Y, cs - 3, cs - 3, 0xf7f7f5, 0xffffffffu); continue; }
        if (j == i) { rect(cr, X, Y, cs - 3, cs - 3, PALE, RULE); col(cr, MUTED); txt(cr, X + cs / 2, Y + cs / 2 + 5, 14, 0, 1, "1"); continue; }
        int w = j - i; uint64_t sl[W_MAXS]; witt_int_to_slots(g->a[i][j], g->p, g->s, sl);
        rect(cr, X, Y, cs - 3, cs - 3, 0xffffff, RULE);
        double sw = (cs - 9) / g->s;
        for (int h = 0; h < g->s; h++) {
            int inL = h < w;
            unsigned c = inL ? 0xdbeafe : 0xffedd5;
            if ((part == 1 && !inL) || (part == 2 && inL)) c = 0xf3f4f6;
            rect(cr, X + 3 + h * sw, Y + 14, sw - 2, cs - 24, c, 0xffffffffu);
            col(cr, sl[h] ? INK : MUTED); txt(cr, X + 3 + h * sw + sw / 2 - 1, Y + cs / 2 + 9, 13, sl[h] != 0, 1, "%llu", (unsigned long long)sl[h]);
        }
        col(cr, MUTED); txt(cr, X + cs / 2, Y + 11, 9.5, 0, 1, "%llu", (unsigned long long)g->a[i][j]);
    }
}
static void v_unitri(cairo_t *cr)
{
    uint64_t p = 3; int s = 3;
    utmat g, N, h, prod; ut_identity(&g, p, s);
    uint64_t seed = g_seed;
    for (int i = 0; i < g.n; i++) for (int j = i + 1; j < g.n; j++) g.a[i][j] = rng_below(&seed, g.mod);
    ut_normal_form(&g, &N, &h);
    ut_mul(&prod, &N, &h);
    double cs = 74, y = 170;
    utdraw(cr, &g, 50, y, cs, "g", 0);
    col(cr, INK); txt(cr, 50 + 4 * cs + 18, y + 2 * cs, 26, 0, 1, "=");
    utdraw(cr, &N, 50 + 4 * cs + 40, y, cs, "N(g) in L", 1);
    col(cr, INK); txt(cr, 50 + 8 * cs + 58, y + 2 * cs, 26, 0, 1, "·");
    utdraw(cr, &h, 50 + 8 * cs + 80, y, cs, "h in H", 2);
    double py = y + 4 * cs + 30;
    col(cr, INK);
    txt(cr, 50, py, 13, 0, 0, "G = UT_4(W_3(F_3)) = UT_4(Z/27). Small number in a cell: the entry mod 27; the three boxes: its Witt slots 0, 1, 2.");
    py += 22;
    txt(cr, 50, py, 13, 0, 0, "Blue slots: slots 0..w-1 of a step-w entry (the L coordinates). Orange: slots w..s-1 (the ideal I_w, where H lives).");
    py += 28;
    int ok = ut_equal(&prod, &g) && ut_in_L(&N) && ut_in_H(&h);
    col(cr, ok ? GREEN : RED); txt(cr, 50, py, 14, 1, 0, "N(g) h = g: %s;  N(g) in L: %s;  h in H: %s", ut_equal(&prod, &g) ? "yes" : "no", ut_in_L(&N) ? "yes" : "no", ut_in_H(&h) ? "yes" : "no");
    py += 26;
    FILE *nul = fopen("/dev/null", "w"); int f = ut_checks(nul, p, s, 100, 1); fclose(nul);
    col(cr, f ? RED : GREEN); txt(cr, 50, py, 13, 0, 0, "ut_checks on 100 random elements (uniqueness, N(gh) = N(g), N(g N(g')) = N(gg'), central translations, moves): %s", f ? "failures" : "all hold");
    col(cr, MUTED); para(cr, 50, py + 26, CW - 100, 12.5,
         "Lemma 6.1 solves g = N(g) h step by step in increasing step order, splitting each entry's slots at its step. Packets (Lemma 6.2) are spanned by normal-form "
         "monomials of small weight in the W0 = C(s+2,3) slot coordinates of L. Press r for another g.");
}

/* ---- 7. Hermite ---- */
static hermite R_h; static int R_ready;
static void v_hermite(cairo_t *cr)
{
    if (!R_ready) { char err[256]; memset(&R_h, 0, sizeof R_h); hermite_build(&R_h, 3, 2, 5, err, sizeof err); R_ready = 1; }
    int N = R_h.N; double cs = 78, x0 = 60, y0 = 150;
    double mx = 0;
    for (int i = 0; i < N * N; i++) { double v = fabs(rat_to_double(&R_h.R[i])); if (v > 0 && log10(v) > mx) mx = log10(v); }
    col(cr, INK); txt(cr, x0, y0 - 16, 15, 1, 0, "R_t for m = %d nodes, nu = %d, t = %ld  (exact rationals)", R_h.m, R_h.nu, R_h.t);
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        const rat *e = &R_h.R[i * N + j];
        double v = rat_to_double(e);
        double t = v == 0 ? 0 : (log10(fabs(v)) + 1) / (mx + 1); if (t < 0) t = 0.05; if (t > 1) t = 1;
        if (v == 0) rect(cr, x0 + j * cs, y0 + i * cs, cs - 2, cs - 2, 0xf7f7f5, 0xffffffffu);
        else { if (v > 0) cairo_set_source_rgb(cr, 1 - 0.75 * t, 1 - 0.55 * t, 1); else cairo_set_source_rgb(cr, 1, 1 - 0.55 * t, 1 - 0.75 * t);
               cairo_rectangle(cr, x0 + j * cs, y0 + i * cs, cs - 2, cs - 2); cairo_fill(cr); }
        char b[64]; rat_sprint(b, sizeof b, e);
        if (strlen(b) > 9) snprintf(b, sizeof b, "%.3g", v);
        col(cr, v == 0 ? MUTED : INK); txt(cr, x0 + j * cs + cs / 2, y0 + i * cs + cs / 2 + 5, 13, 0, 1, "%s", b);
    }
    double px = x0 + N * cs + 40, py = y0;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "Section 7.3");
    py += 24;
    py = para(cr, px, py, CW - 40 - px, 13,
              "Phi samples the first nu Taylor coefficients at the nodes 0..m-1 of a polynomial of degree < m nu; tau_t translates by t. "
              "R_t = Phi tau_t Phi^-1 moves samples at j to samples at j + t, which is how packets are transported between lists.");
    py += 10;
    struct { const char *k; int ok; } ck[4] = { { "R_t R_-t = I", R_h.ok_inv }, { "samples at j become samples at t + j", R_h.ok_shift },
                                                 { "denominators divide (m!)^(2 nu)", R_h.ok_den }, { "Phi invertible mod every p in (m, m+60)", R_h.ok_modp } };
    for (int i = 0; i < 4; i++) { col(cr, ck[i].ok ? GREEN : RED); txt(cr, px, py, 13.5, 1, 0, "%s  %s", ck[i].ok ? "✓" : "✗", ck[i].k); py += 22; }
    py += 10;
    col(cr, INK); txt(cr, px, py, 13.5, 0, 0, "Lemma 7.3: h_row(R_t) = %.4f", R_h.hrow); py += 20;
    txt(cr, px, py, 13.5, 0, 0, "bound 10 m nu log(2 + m + |t|) = %.4f", R_h.hbound); py += 30;
    double bw = CW - 40 - px - 20;
    rect(cr, px, py, bw, 16, PALE, RULE);
    rect(cr, px, py, bw * R_h.hrow / R_h.hbound, 16, TEAL, 0xffffffffu);
    col(cr, MUTED); txt(cr, px, py + 32, 12, 0, 0, "the height uses %.1f%% of the allowance", 100 * R_h.hrow / R_h.hbound);
    py += 60;
    col(cr, MUTED); para(cr, px, py, CW - 40 - px, 12.5,
         "Colour: blue positive, red negative, darker = larger |entry| (log scale). `abcp hermite` also writes masks in UT_{s+1}(Z) "
         "as words of first-superdiagonal moves and checks their length against U_s = 3 s^3 2^s.");
}

/* ---- 8. four points ---- */
static chain C_c; static int C_ready;
static void chain_once(void) { if (!C_ready) { chain_build(&C_c, 0.5, 2, 16); C_ready = 1; } }
static void v_points(cairo_t *cr)
{
    chain_once();
    const fourpts *f = &C_c.f;
    /* schematic: true shape, with t and G exaggerated */
    double ox = 270, oy = 440, sc = 205;
    double tl = 0.42, ll = 0.55, GG = 2.2;            /* drawn values */
    #define SX(x) (ox + (x) * sc)
    #define SY(y) (oy - (y) * sc)
    double Ax = -1, Lx = 0, Mx = ll, Tx = ll + GG;
    cola(cr, BLUE, 0.08);
    cairo_move_to(cr, SX(Ax), SY(0)); cairo_line_to(cr, SX(Lx), SY(tl)); cairo_line_to(cr, SX(Mx), SY(tl)); cairo_line_to(cr, SX(Tx), SY(0)); cairo_close_path(cr); cairo_fill(cr);
    line(cr, SX(Ax), SY(0), SX(Tx), SY(0), MUTED, 1.2, 1);
    col(cr, BLUE); cairo_set_line_width(cr, 2.2);
    cairo_move_to(cr, SX(Ax), SY(0)); cairo_line_to(cr, SX(Lx), SY(tl)); cairo_line_to(cr, SX(Mx), SY(tl)); cairo_line_to(cr, SX(Tx), SY(0)); cairo_stroke(cr);
    /* break marks on MT */
    double bxm = SX(Mx + GG * 0.55), bym = SY(tl * 0.45);
    col(cr, BG); cairo_rectangle(cr, bxm - 9, bym - 9, 18, 18); cairo_fill(cr);
    line(cr, bxm - 10, bym + 6, bxm - 2, bym - 6, INK, 1.4, 0); line(cr, bxm + 2, bym + 6, bxm + 10, bym - 6, INK, 1.4, 0);
    struct { double x, y; const char *n; } P[4] = { { Ax, 0, "A = (-1, 0)" }, { Lx, tl, "L = (0, t)" }, { Mx, tl, "M = (l, t)" }, { Tx, 0, "T = (l + G, 0)" } };
    for (int i = 0; i < 4; i++) { dot(cr, SX(P[i].x), SY(P[i].y), 5, INK); col(cr, INK); txt(cr, SX(P[i].x), SY(P[i].y) + (P[i].y > 0 ? -12 : 22), 13, 1, 1, "%s", P[i].n); }
    col(cr, MUTED); txt(cr, SX((Ax + Tx) / 2), SY(0) + 44, 12, 0, 1, "s_A = |AT|, the direct route");
    txt(cr, SX(0.2), SY(tl) - 34, 12, 0, 1, "w = half-perimeter of the hull of A, L, M, T");
    col(cr, MUTED); txt(cr, 60, 128, 12.5, 0, 0, "Not to scale: the true t is about 10^-43 and G about 10^20. The numbers on the right are the true ones.");
    double px = 860, py = 140;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "Section 11.1 at eta = 0.5, s = 2"); py += 26;
    char b[64];
    struct { const char *k; double v; } rows[] = { { "C_mask", f->Cmask }, { "G = 2 C_mask", f->G }, { "t", f->t }, { "|AL| - 1", f->dAL }, { "|MT| - G", f->dMT },
                                                   { "w = half-perimeter", f->w }, { "e = w - s_A (the gain)", f->e }, { "t^2/6", f->t * f->t / 6 }, { "c0", f->c0 } };
    for (unsigned i = 0; i < sizeof rows / sizeof rows[0]; i++) { snprintf(b, sizeof b, "%.6g", rows[i].v); col(cr, MUTED); txt(cr, px, py, 13, 0, 0, "%s", rows[i].k); col(cr, INK); txt(cr, px + 200, py, 13, 1, 0, "%s", b); py += 21; }
    py += 8;
    int all = f->ok111a && f->ok111b && f->ok112a && f->ok112b && f->ok112c;
    col(cr, all ? GREEN : RED); txt(cr, px, py, 13.5, 1, 0, "(11.1) and (11.2): %s", all ? "all hold" : "some fail"); py += 20;
    col(cr, MUTED); py = para(cr, px, py, CW - 40 - px, 12, "computed without cancellation, so e ~ t^2 is right even though t^2 ~ 10^-86");
    /* Figure 5 */
    int m = 6; double fx = 80, fy = 560, cs = 26;
    col(cr, INK); txt(cr, fx, fy - 12, 14, 1, 0, "Figure 5 (m = %d): which factor is tested", m);
    for (int j = 0; j < m; j++) for (int k = 0; k < m; k++) {
        rect(cr, fx + k * cs, fy + j * cs, cs - 2, cs - 2, j == k ? 0xfed7aa : 0xdbeafe, 0xffffffffu);
        col(cr, INK); txt(cr, fx + k * cs + cs / 2 - 1, fy + j * cs + cs / 2 + 4, 12, 1, 1, j == k ? "C" : "U");
    }
    FILE *nul = fopen("/dev/null", "w"); int okp = 1; for (int mm = 2; mm <= 20; mm++) okp &= positions_check(mm, nul, 0); fclose(nul);
    double tx = fx + m * cs + 30;
    col(cr, INK); para(cr, tx, fy + 10, 560, 12.5,
                       "Row j: test position j; column k: distinguished position. C = the candidate factor, U = an unrelated one. "
                       "Removing factor j from the m - 1 mismatched words of row j leaves X_{m-1} relabelled, so the m^2 pairs cost 2m error terms, not m^2.");
    col(cr, okp ? GREEN : RED); txt(cr, tx, fy + 96, 13, 1, 0, "grouping identity checked for m = 2..20: %s", okp ? "holds" : "fails");
    col(cr, MUTED); txt(cr, tx, fy + 120, 12, 0, 0, "The values of the tensor functional H come from Theorem 9.1, imported from [34]; abcview does not compute H.");
    #undef SX
    #undef SY
}

/* ---- 9. ladder ---- */
static double slog(huge x)   /* super-logarithm base e: slog(e^y) = 1 + slog(y), slog(y) = y - 1 on (0, 1] */
{
    double v = x.v; int h = x.h;
    while (v > 1) { v = log(v); h++; }
    if (v <= 0) return h - 1;
    return h + v - 1;
}
static huge hd(double v) { huge x = { 0, v }; return x; }
static huge hl(double lg) { return huge_log(lg); }
static huge hh(int h, double v) { huge x = { h, v }; return x; }
static void v_ladder(cairo_t *cr)
{
    chain_once();
    const chain *c = &C_c;
    double eta = 0.5, ls = ceil(1e9 / eta) * log(2.0), llk = 120 * ls + log(log(2.0));
    struct { const char *name, *where; huge v; unsigned color; } R[] = {
        { "1/eps", "Section 4: eps = eta/1000", hd(1 / c->eps), BLUE },
        { "E = ceil(3/eps)", "(4.3)", hd(c->E), BLUE },
        { "U0 = E(E+1)/2", "Section 4", hd((double)c->U0), BLUE },
        { "1/beta", "(8.7)", hd(1 / c->beta), TEAL },
        { "C_mask", "(8.8)", hd(c->Cmask), TEAL },
        { "1/t", "Section 11.1", hd(1 / c->f.t), TEAL },
        { "1/e (inverse gain)", "Section 11.1", hd(1 / c->f.e), TEAL },
        { "least B for (12.6)", "Section 12", hd(c->Bmin), PURPLE },
        { "N labels", "(8.1)", hl(c->logN), PURPLE },
        { "m*", "(8.1)", hl(c->logmstar), PURPLE },
        { "s = 2^ceil(10^9/eta)", "Appendix A (paper's s)", hl(ls), ORANGE },
        { "k = 2^(s^120)", "Appendix A", hh(2, llk), ORANGE },
        { "M, Lambda <= e^(k^10)", "Appendix A", hh(3, llk + log(10.0)), ORANGE },
        { "Theorem D bound", "exp exp exp(10^12/eta)", hh(3, 1e12 / eta), RED },
        { "Theorem A threshold", "tow6(10^15 N), from [35]", hh(6, 2e15 * log(2.0)), RED },
    };
    int n = sizeof R / sizeof R[0];
    double x0 = 330, y0 = 150, w = 830, rh = 34, smax = 10;
    for (int k = 0; k <= (int)smax; k++) {
        double X = x0 + k / smax * w;
        line(cr, X, y0 - 6, X, y0 + n * rh, k ? 0xeceef1 : RULE, 1, 0);
        col(cr, MUTED); txt(cr, X, y0 - 12, 11.5, 0, 1, "%d", k);
    }
    col(cr, MUTED); txt(cr, 40, y0 - 34, 12.5, 0, 0, "Scale: slog x, the number of times log must be applied to bring x down to 1, plus a fraction. 10^100 is about 3.5; Theorem A's threshold about 9.2.");
    for (int i = 0; i < n; i++) {
        double y = y0 + i * rh, s = slog(R[i].v);
        col(cr, INK); txt(cr, 40, y + 16, 13, 1, 0, "%s", R[i].name);
        col(cr, MUTED); txt(cr, 40, y + 30, 11, 0, 0, "%s", R[i].where);
        rect(cr, x0, y + 8, s / smax * w, rh - 16, 0xffffffffu, 0xffffffffu);
        cola(cr, R[i].color, 0.75); cairo_rectangle(cr, x0, y + 8, s / smax * w, rh - 16); cairo_fill(cr);
        char b[96]; huge_sprint(b, sizeof b, R[i].v);
        if (s / smax > 0.7) { col(cr, 0xffffff); txt(cr, x0 + s / smax * w - 8, y + 22, 12.5, 1, 2, "%s", b); }
        else { col(cr, INK); txt(cr, x0 + s / smax * w + 8, y + 22, 12.5, 0, 0, "%s", b); }
    }
    col(cr, MUTED);
    para(cr, 40, y0 + n * rh + 24, CW - 80, 12.5,
         "Blue and teal: the chain computed in the paper's order with a small Witt length s = 2 (`abcp params`). Purple: the least B for which (12.1) "
         "and the final contradiction (12.6) hold, and the label counts it forces. Orange and red: the paper's own s = 2^ceil(10^9/eta) and the bounds of Theorems A and D. "
         "Numbers beyond a double are held as iterated exponentials.");
}

/* ---- 10. status ---- */
static void v_status(cairo_t *cr)
{
    double y = 116, rh = 18.6;
    col(cr, MUTED); txt(cr, 40, y, 12.5, 1, 0, "SECTION"); txt(cr, 120, y, 12.5, 1, 0, "ITEM"); txt(cr, 520, y, 12.5, 1, 0, "STATUS");
    y += 10;
    for (int i = 0; i < abcp_nstatus; i++) {
        const char *st = abcp_status[i][2];
        unsigned c = !strncmp(st, "IMPORTED", 8) ? RED : !strncmp(st, "DESCRIBED", 9) ? MUTED : !strncmp(st, "COMPUTED", 8) ? GREEN : TEAL;
        if (i % 2) rect(cr, 36, y + 4, CW - 72, rh, 0xf3f4f6, 0xffffffffu);
        col(cr, INK); txt(cr, 40, y + 17.5, 12, 0, 0, "%s", abcp_status[i][0]); txt(cr, 120, y + 17.5, 12, 0, 0, "%s", abcp_status[i][1]);
        col(cr, c); txt(cr, 520, y + 17.5, 12, 1, 0, "%s", st);
        y += rh;
    }
    col(cr, MUTED);
    para(cr, 40, y + 22, CW - 80, 12, "IMPORTED: a theorem of a companion preprint ([34] adelic comparison for tensors, [35] Vojta's conjecture and the explicit threshold, "
         "[36] asymptotic spectrum of tensors). DESCRIBED: stated in the paper and shown in the output, not executed. No part of this program checks the proof.");
}

/* ======================= drivers ======================= */
/* ---- 11-13. the local saving (2.1) at real triples, its margin and the crossover ---- */
static int g_rec = 0;                 /* which record triple views 12 and 13 show (key t steps) */
typedef struct { double H, q, nu, heur, eta; int rec, E; uint64_t b; } sw_pt;
static sw_pt *SW; static long SW_n = -1; static double SW_recipe_min;
static void sweep_once(void)
{
    if (SW_n >= 0) return;
    if (T_n < 0) { T_hits = malloc(sizeof(hit) * 20000); T_n = abc_search(g_N, 1.0, T_hits, 20000, &T_h1); if (T_n > 20000) T_n = 20000; }
    SW = calloc((size_t)(T_n + sv_nrecords), sizeof(sw_pt)); SW_n = 0; SW_recipe_min = INFINITY;
    char err[256];
    for (long i = 0; i < T_n + sv_nrecords; i++) {
        triple t; triple_init(&t); int ok;
        if (i < sv_nrecords) ok = triple_parse(&t, sv_records[i][0], sv_records[i][1], sv_records[i][2], err, sizeof err);
        else { if (T_hits[i - sv_nrecords].q < 1.1) { triple_clear(&t); continue; } ok = triple_set_u64(&t, T_hits[i - sv_nrecords].a, T_hits[i - sv_nrecords].b, err, sizeof err); }
        if (ok) {
            shape s; shape_from_triple(&t, &s);
            double em = shape_eta_max(&s) * (1 - 1e-12), eta = g_eta < em ? g_eta : em;
            sv_res r; sv_best(&s, eta, eta / 1000, 40, 0, &r);
            sw_pt *p = &SW[SW_n++]; p->H = s.H; p->q = s.q; p->nu = r.nu; p->heur = r.heur / s.H; p->eta = eta; p->rec = i < sv_nrecords; p->E = r.E; p->b = r.b;
            if (i < sv_nrecords) { sv_res rr; if (sv_recipe(&s, eta, 0, &rr) && rr.nu < SW_recipe_min) SW_recipe_min = rr.nu; }
        }
        triple_clear(&t);
    }
}
static void v_sweep(cairo_t *cr)
{
    sweep_once();
    double x0 = 100, y0 = 120, w = 760, h = 560, Hmax = 50, ylo = -0.45, yhi = 1.05;
    #define SX(H) (x0 + (H) / Hmax * w)
    #define SY(v) (y0 + h - ((v) - ylo) / (yhi - ylo) * h)
    rect(cr, x0, y0, w, h, 0xffffff, RULE);
    for (double v = -0.4; v <= 1.0 + 1e-9; v += 0.1) { line(cr, x0, SY(v), x0 + w, SY(v), fabs(v) < 1e-9 ? MUTED : 0xeef0f3, 1, 0); col(cr, MUTED); txt(cr, x0 - 8, SY(v) + 4, 12, 0, 2, "%+.1f", fabs(v) < 1e-9 ? 0.0 : v); }
    for (int H = 0; H <= 50; H += 10) { line(cr, SX(H), y0 + h, SX(H), y0 + h + 4, MUTED, 1, 0); col(cr, MUTED); txt(cr, SX(H), y0 + h + 18, 12, 0, 1, "%d", H); }
    col(cr, INK); txt(cr, x0 + w / 2, y0 + h + 40, 13, 0, 1, "H = log c   (c up to %.0e from the search, the 13 records above)", (double)g_N);
    cairo_save(cr); cairo_translate(cr, x0 - 58, y0 + h / 2); cairo_rotate(cr, -PI / 2); col(cr, INK); txt(cr, 0, 0, 13, 0, 1, "sum over places / (T H)   (2.1) needs <= -eta/4"); cairo_restore(cr);
    /* the band of targets -eta/4 */
    line(cr, x0, SY(-g_eta / 4), x0 + w, SY(-g_eta / 4), PURPLE, 1.5, 1);
    long nhold = 0, nneg = 0; double bestnu = INFINITY;
    for (long i = 0; i < SW_n; i++) {
        sw_pt *p = &SW[i];
        if (p->H > Hmax) continue;
        double yh = SY(p->heur), yb = SY(p->nu > yhi - 0.02 ? yhi - 0.02 : p->nu);
        cola(cr, p->rec ? ORANGE : BLUE, 0.25); cairo_set_line_width(cr, 1); cairo_move_to(cr, SX(p->H), yh); cairo_line_to(cr, SX(p->H), yb); cairo_stroke(cr);
        cola(cr, p->rec ? ORANGE : BLUE, 0.9); cairo_new_path(cr); cairo_arc(cr, SX(p->H), yh, p->rec ? 3.2 : 2.2, 0, 2 * PI); cairo_set_line_width(cr, 1.2); cairo_stroke(cr);
        dot(cr, SX(p->H), yb, p->rec ? 4.2 : 2.8, p->rec ? ORANGE : BLUE);
        nhold += p->nu <= -p->eta / 4; nneg += p->nu < 0; if (p->nu < bestnu) bestnu = p->nu;
    }
    /* legend */
    double lx = SX(22), ly = SY(-0.27);
    rect(cr, lx - 10, ly - 16, x0 + w - lx, 96, 0xffffff, RULE);
    dot(cr, lx, ly - 4, 4, ORANGE); col(cr, INK); txt(cr, lx + 10, ly, 12, 0, 0, "record triples (quality > 1.5)");
    dot(cr, lx, ly + 16, 3, BLUE); col(cr, INK); txt(cr, lx + 10, ly + 20, 12, 0, 0, "abc hits with quality >= 1.1, c <= %.0e", (double)g_N);
    col(cr, INK); cairo_new_path(cr); cairo_arc(cr, lx, ly + 36, 3, 0, 2 * PI); cairo_set_line_width(cr, 1.2); cairo_stroke(cr);
    txt(cr, lx + 10, ly + 40, 12, 0, 0, "hollow: the heuristic (R - log B)/2H; filled: exact, best E, b");
    line(cr, lx - 5, ly + 56, lx + 5, ly + 56, PURPLE, 1.5, 1);
    col(cr, INK); txt(cr, lx + 10, ly + 60, 12, 0, 0, "needed at eta = %.2g: -eta/4 = %.3f (less at lower quality)", g_eta, -g_eta / 4);
    /* panel */
    double px = 900, py = 130;
    col(cr, INK); txt(cr, px, py, 16, 1, 0, "%ld real triples", SW_n); py += 26;
    col(cr, RED); txt(cr, px, py, 14, 1, 0, "(2.1) holds at %ld of them", nhold); py += 20;
    col(cr, INK); txt(cr, px, py, 13, 0, 0, "the sum is negative at %ld", nneg); py += 20;
    txt(cr, px, py, 13, 0, 0, "smallest: %+.4f H", bestnu); py += 30;
    col(cr, INK);
    py = para(cr, px, py, 340, 12.5,
              "Best choice: E from 2 to 40, every base b = ceil(c^(1/k)), J0 = 0 and T -> infinity, the most favourable values. "
              "The vertical strokes are the overheads the heuristic leaves out: each factor G_le = 1 still takes a whole digit, the top "
              "digits of the others are part empty, the T spare degrees cost log b, and a small E loses part of the saving at p | abc.");
    py += 10; col(cr, ORANGE);
    py = para(cr, px, py, 340, 12.5, "The paper's own recipe (E = ceil(3000/eta), so b = 2) is far off this chart:");
    col(cr, INK); txt(cr, px, py + 2, 13, 1, 0, "at least %+.3g H at the records", SW_recipe_min); py += 30;
    col(cr, MUTED);
    para(cr, px, py, 340, 12, "The paper never asks for (2.1) here: Proposition 4.1 starts at H >= H_min, and (4.2) alone needs H >= 6.1e14. "
                               "View l shows where, for each record shape, the saving starts to hold.");
    #undef SX
    #undef SY
}

/* margin colours: blue where (2.1) holds, red where it fails, by how much */
static void margin_col(cairo_t *cr, double m)
{
    double t;
    if (m <= 0) { t = fmin(1, -m / 0.15); cairo_set_source_rgb(cr, 0.93 - 0.78 * t, 0.94 - 0.55 * t, 0.96 - 0.08 * t); }
    else { t = fmin(1, log10(1 + m / 0.02) / log10(1 + 100 / 0.02)); cairo_set_source_rgb(cr, 0.98 - 0.12 * t, 0.90 - 0.75 * t, 0.88 - 0.75 * t); }
}
static triple MV_t; static shape MV_s; static int MV_rec = -1; static double MV_eta;
static void mv_load(void)
{
    if (MV_rec == g_rec) return;
    char err[256];
    if (MV_rec >= 0) triple_clear(&MV_t);
    triple_init(&MV_t); triple_parse(&MV_t, sv_records[g_rec][0], sv_records[g_rec][1], sv_records[g_rec][2], err, sizeof err);
    shape_from_triple(&MV_t, &MV_s);
    double em = shape_eta_max(&MV_s) * (1 - 1e-12); MV_eta = g_eta < em ? g_eta : em;
    MV_rec = g_rec;
}
static void decomp_bars(cairo_t *cr, double x, double y, double w, double h, const sv_res *r, double H, const char *title)
{
    const char *lab[] = { "heuristic", "eps, size", "empty G", "top digit", "log b", "grouping", "rounding", "sum" };
    double v[8] = { r->heur / H, r->d_size / H, r->d_empty / H, r->d_partial / H, r->d_norm / H, r->d_group / H, (r->d_efin + r->d_rfin + r->d_rinf) / H, r->nu };
    double lo = -0.3, hi = 0.35, cum = 0;
    for (int i = 0; i < 7; i++) { cum += v[i]; if (cum > hi) hi = cum; if (cum < lo) lo = cum; }
    if (v[7] > hi) hi = v[7];
    hi += 0.05;
    #define WY(q) (y + h - ((q) - lo) / (hi - lo) * h)
    rect(cr, x, y, w, h, 0xffffff, RULE);
    col(cr, INK); txt(cr, x, y - 10, 14, 1, 0, "%s", title);
    line(cr, x, WY(0), x + w, WY(0), MUTED, 1, 0);
    line(cr, x, WY(-r->zeta), x + w, WY(-r->zeta), PURPLE, 1.5, 1);
    col(cr, PURPLE); txt(cr, x + w - 6, WY(-r->zeta) + 14, 11, 0, 2, "needed: %.3f", -r->zeta);
    double bw = w / 8; cum = 0;
    for (int i = 0; i < 8; i++) {
        double a = i < 7 ? cum : 0, b = i < 7 ? cum + v[i] : v[7];
        double bx = x + bw * i + bw * 0.15, top = WY(a > b ? a : b), ht = fabs(WY(a) - WY(b)); if (ht < 1.5) ht = 1.5;
        unsigned f = i == 7 ? (r->holds ? 0x93c5fd : 0xfdba74) : (v[i] > 0 ? 0xfca5a5 : 0x86efac), s = i == 7 ? (r->holds ? BLUE : ORANGE) : (v[i] > 0 ? RED : GREEN);
        rect(cr, bx, top, bw * 0.7, ht, f, s);
        col(cr, INK); txt(cr, bx + bw * 0.35, y + h + 15, 10.5, i == 7, 1, "%s", lab[i]);
        col(cr, MUTED); txt(cr, bx + bw * 0.35, top - 4, 10.5, 0, 1, "%+.3f", v[i]);
        if (i < 7) cum = b;
    }
    #undef WY
}
static void v_margin(cairo_t *cr)
{
    mv_load();
    const shape *s = &MV_s; double eta = MV_eta;
    int Emax = 16; long ks[64]; uint64_t bs[64]; int nk = 0;
    { u128 prev = 0; for (long k = 1; nk < 64; k++) { sv_par P = { eta, eta / 1000, 2, k, 0, 0 }; sv_res r; if (!sv_eval(s, &P, &r)) break; if (r.b != prev) { ks[nk] = k; bs[nk] = r.b; nk++; prev = r.b; } if (r.b == 2) break; } }
    col(cr, INK); txt(cr, 40, 122, 15, 1, 0, "%s", s->name);
    col(cr, MUTED); txt(cr, 40, 142, 12.5, 0, 0, "H = %.3f, R = %.3f, quality %.4f, tested at eta = %.3g (needs sum <= %.4f H).  Key t: next record triple.", s->H, s->R, s->q, eta, -eta / 4);
    double x0 = 110, y0 = 196, gw = 600, gh = 450, cw = gw / nk, ch = gh / (Emax - 1);
    sv_res best; memset(&best, 0, sizeof best); int have = 0;
    for (int E = 2; E <= Emax; E++) for (int i = 0; i < nk; i++) {
        sv_par P = { eta, eta / 1000, E, ks[i], 0, 0 }; sv_res r; sv_eval(s, &P, &r);
        double X = x0 + i * cw, Y = y0 + (E - 2) * ch;
        margin_col(cr, r.nu + r.zeta); cairo_rectangle(cr, X + 1, Y + 1, cw - 2, ch - 2); cairo_fill(cr);
        if (!r.ok_max) { col(cr, 0x7f1d1d); cairo_set_line_width(cr, 1); cairo_move_to(cr, X + cw / 2 - 3, Y + ch / 2 - 3); cairo_line_to(cr, X + cw / 2 + 3, Y + ch / 2 + 3); cairo_move_to(cr, X + cw / 2 + 3, Y + ch / 2 - 3); cairo_line_to(cr, X + cw / 2 - 3, Y + ch / 2 + 3); cairo_stroke(cr); }
        if (!have || r.ok_max > best.ok_max || (r.ok_max == best.ok_max && r.total < best.total)) { best = r; have = 1; }
    }
    for (int i = 0; i < nk; i++) if (best.b == bs[i]) {
        double X = x0 + i * cw, Y = y0 + (best.E - 2) * ch;
        col(cr, INK); cairo_set_line_width(cr, 2.5); cairo_rectangle(cr, X + 1, Y + 1, cw - 2, ch - 2); cairo_stroke(cr);
    }
    for (int E = 2; E <= Emax; E++) { col(cr, MUTED); txt(cr, x0 - 8, y0 + (E - 2) * ch + ch / 2 + 4, 11.5, 0, 2, "%d", E); }
    for (int i = 0; i < nk; i++) {
        char b[32]; if (bs[i] < 100000) snprintf(b, sizeof b, "%llu", (unsigned long long)bs[i]); else snprintf(b, sizeof b, "%.1e", (double)bs[i]);
        cairo_save(cr); cairo_translate(cr, x0 + i * cw + cw / 2 + 4, y0 + gh + 8); cairo_rotate(cr, -PI / 4); col(cr, MUTED); txt(cr, 0, 0, 11, 0, 2, "%s", b); cairo_restore(cr);
    }
    col(cr, INK); txt(cr, x0 + gw / 2, y0 + gh + 62, 12.5, 0, 1, "base b = ceil(c^(1/k)), k = 1, 2, ... (left: b = c)");
    cairo_save(cr); cairo_translate(cr, x0 - 40, y0 + gh / 2); cairo_rotate(cr, -PI / 2); col(cr, INK); txt(cr, 0, 0, 12.5, 0, 1, "E, the largest exponent group (4.3)"); cairo_restore(cr);
    /* colour key */
    double kx = x0, ky = y0 - 18;
    for (int i = 0; i < 120; i++) { double m = i < 20 ? -0.15 + i * 0.0075 : pow(10, (i - 20) / 100.0 * log10(1 + 100 / 0.02)) * 0.02 - 0.02; margin_col(cr, m); cairo_rectangle(cr, kx + i * 2.2, ky - 8, 2.3, 9); cairo_fill(cr); }
    col(cr, MUTED); txt(cr, kx + 268, ky, 11, 0, 0, "blue: (2.1) holds, red: fails (by 0.01 H ... 100 H);  x: bound 3H at infinity fails;  box: best");
    decomp_bars(cr, 770, 220, 480, 290, &best, s->H, "the best cell, split as in `abcp saving` (x H)");
    col(cr, INK);
    double py = para(cr, 770, 570, 480, 12.5,
         "Left to right in the bars: the paper's heuristic net saving (R - log B)/2, then what the exact sum adds to it. A larger E saves more at p | abc "
         "but adds factors G_le = 1, each a whole digit; a larger b makes every digit cost more. No cell is blue at any real record triple.");
    (void)py;
}

static void v_cross(cairo_t *cr)
{
    mv_load();
    const shape *s = &MV_s; double eta = MV_eta;
    static int cached = -1; static double xs[200], yb[200], yr[200]; static int n; static sv_cross X;
    if (cached != g_rec) {
        n = 0;
        for (int i = 0; i <= 15 * 10; i++) {
            double lam = pow(10, i / 10.0); shape sc; shape_scale(s, lam, &sc); sv_res rb, rr;
            sv_best(&sc, eta, eta / 1000, 40, 0, &rb);
            xs[n] = log10(sc.H); yb[n] = rb.nu; yr[n] = sv_recipe(&sc, eta, 0, &rr) ? rr.nu : NAN; n++;
            if (log10(sc.H) > 16) break;
        }
        sv_crossover(s, eta, 40, 1e14, &X);
        cached = g_rec;
    }
    col(cr, INK); txt(cr, 40, 122, 15, 1, 0, "%s, scaled up", s->name);
    col(cr, MUTED); txt(cr, 40, 142, 12.5, 0, 0, "Every log p is multiplied by lambda: quality and exponent pattern stay, H grows. Sizes only, as in `triple --hypothetical`.  Key t: next record.");
    double x0 = 100, y0 = 175, w = 760, h = 440, xlo = 1, xhi = 16, ylo = -0.3, yhi = 0.6;
    #define CX(v) (x0 + ((v) - xlo) / (xhi - xlo) * w)
    #define CY(v) (y0 + h - ((v) - ylo) / (yhi - ylo) * h)
    rect(cr, x0, y0, w, h, 0xffffff, RULE);
    for (double v = -0.3; v <= yhi + 1e-9; v += 0.1) { line(cr, x0, CY(v), x0 + w, CY(v), fabs(v) < 1e-9 ? MUTED : 0xeef0f3, 1, 0); col(cr, MUTED); txt(cr, x0 - 8, CY(v) + 4, 12, 0, 2, "%+.1f", fabs(v) < 1e-9 ? 0.0 : v); }
    for (int e = 1; e <= 16; e++) { line(cr, CX(e), y0 + h, CX(e), y0 + h + 4, MUTED, 1, 0); col(cr, MUTED); txt(cr, CX(e), y0 + h + 18, 12, 0, 1, "10^%d", e); }
    col(cr, INK); txt(cr, x0 + w / 2, y0 + h + 40, 13, 0, 1, "H = log c (log scale)");
    cairo_save(cr); cairo_translate(cr, x0 - 58, y0 + h / 2); cairo_rotate(cr, -PI / 2); col(cr, INK); txt(cr, 0, 0, 13, 0, 1, "sum over places / (T H)"); cairo_restore(cr);
    line(cr, x0, CY(-eta / 4), x0 + w, CY(-eta / 4), PURPLE, 1.5, 1);
    col(cr, PURPLE); txt(cr, x0 + w - 6, CY(-eta / 4) + 16, 12, 0, 2, "needed: -eta/4 = %.3f", -eta / 4);
    line(cr, x0, CY(-(1 - 1 / s->q) / 2), x0 + w, CY(-(1 - 1 / s->q) / 2), 0x9ca3af, 1, 1);
    col(cr, MUTED); txt(cr, CX(3.2), CY(-(1 - 1 / s->q) / 2) + 15, 11.5, 0, 0, "the heuristic limit (R - H)/2H = %.3f", -(1 - 1 / s->q) / 2);
    cairo_save(cr); cairo_rectangle(cr, x0, y0, w, h); cairo_clip(cr);
    int pen = 0; col(cr, BLUE); cairo_set_line_width(cr, 2.5);
    for (int i = 0; i < n; i++) { double Y = CY(fmin(yb[i], yhi + 0.05)); if (!pen) { cairo_move_to(cr, CX(xs[i]), Y); pen = 1; } else cairo_line_to(cr, CX(xs[i]), Y); }
    cairo_stroke(cr);
    pen = 0; col(cr, ORANGE); cairo_set_line_width(cr, 2.5);
    for (int i = 0; i < n; i++) { if (isnan(yr[i])) continue; double Y = CY(fmin(yr[i], yhi + 0.05)); if (!pen) { cairo_move_to(cr, CX(xs[i]), Y); pen = 1; } else cairo_line_to(cr, CX(xs[i]), Y); }
    cairo_stroke(cr);
    cairo_restore(cr);
    col(cr, BLUE); txt(cr, CX(2.6), CY(0.45), 12.5, 1, 0, "best free E and b");
    col(cr, ORANGE); txt(cr, CX(8.6), CY(0.45), 12.5, 1, 0, "the paper's recipe, E = ceil(3000/eta)");
    struct { double H; const char *lab; unsigned c; } M[] = {
        { s->H, "this triple", INK }, { X.H_neg, "sum < 0", BLUE }, { X.H_free, "(2.1), best choice", BLUE },
        { X.H_recipe, "(2.1), recipe", ORANGE }, { X.H_42, "(4.2)", RED } };
    for (int i = 0; i < 5; i++) {
        if (!isfinite(M[i].H) || log10(M[i].H) < xlo || log10(M[i].H) > xhi) continue;
        double Xp = CX(log10(M[i].H));
        line(cr, Xp, y0, Xp, y0 + h, M[i].c, 1.2, 1);
        cairo_save(cr); cairo_translate(cr, Xp - 4, y0 + 8 + (i % 2) * 0); cairo_rotate(cr, -PI / 2); col(cr, M[i].c); txt(cr, 0, 0, 11.5, 1, 2, "%s", M[i].lab); cairo_restore(cr);
    }
    col(cr, MUTED);
    para(cr, x0, y0 + h + 62, w, 12,
         "Best: E in 2..40 and bases b from 2 up, J0 = 0, T -> infinity. Recipe: eps = eta/1000, E = ceil(3/eps), k = ceil((U0 + 2)/eps), "
         "so b = 2 until H > k log 2. The paper's recipe curve starts near 10^6 H at the real triple and falls through the target near H = 10^8.");
    #undef CX
    #undef CY
    double px = 900, py = 190;
    col(cr, INK); txt(cr, px, py, 15, 1, 0, "The height ladder at eta = %.3g", eta); py += 28;
    struct { const char *a; double H; unsigned c; } L[] = {
        { "this triple", s->H, INK }, { "best E, b: sum < 0", X.H_neg, BLUE }, { "best E, b: (2.1)", X.H_free, BLUE },
        { "paper's recipe: (2.1)", X.H_recipe, ORANGE }, { "paper's (4.2) holds", X.H_42, RED } };
    for (int i = 0; i < 5; i++) {
        col(cr, L[i].c); txt(cr, px, py, 13, 1, 0, "%s", L[i].a);
        double d = L[i].H / log(10.0);
        col(cr, INK);
        if (!isfinite(L[i].H)) txt(cr, px + 200, py, 13, 0, 0, "beyond the scan");
        else if (L[i].H < 1e5) txt(cr, px + 200, py, 13, 0, 0, "H = %.1f", L[i].H);
        else txt(cr, px + 200, py, 13, 0, 0, "H = %.2e", L[i].H);
        col(cr, MUTED);
        if (isfinite(L[i].H)) { if (d < 1e5) txt(cr, px + 200, py + 16, 11.5, 0, 0, "c ~ 10^%.1f", d); else txt(cr, px + 200, py + 16, 11.5, 0, 0, "c ~ 10^(%.2e)", d); }
        py += 40;
    }
    col(cr, INK);
    py = para(cr, px, py + 6, 345, 12.5,
              "Theorem 2.1's H_min lies far beyond (4.2) (Section 8, Appendix A, view 9). The record shapes satisfy (2.1) from H between about 60 and "
              "2000 once E and b are free, and from about 10^8 to 10^9 with the paper's E: still millions of times below what (4.2) asks.");
    py += 6; col(cr, MUTED);
    para(cr, px, py, 345, 12, "So failure at real triples is what the construction predicts: its overheads are fixed in nats while the saving grows like H.");
}

static void draw(cairo_t *cr, int k, double w, double h)
{
    double s = fmin(w / CW, h / CH);
    cairo_save(cr);
    col(cr, BG); cairo_paint(cr);
    cairo_translate(cr, (w - CW * s) / 2, (h - CH * s) / 2);
    cairo_scale(cr, s, s);
    cairo_rectangle(cr, 0, 0, CW, CH); cairo_clip(cr);
    frame(cr, k);
    VIEWS[k].fn(cr);
    cairo_restore(cr);
}
static int render_png(const char *file, int k, double scale)
{
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, (int)(CW * scale), (int)(CH * scale));
    cairo_t *cr = cairo_create(sf);
    draw(cr, k, CW * scale, CH * scale);
    cairo_destroy(cr);
    int ok = cairo_surface_write_to_png(sf, file) == CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(sf);
    if (!ok) fprintf(stderr, "abcview: cannot write %s\n", file);
    return ok;
}
static xcb_visualtype_t *find_visual(xcb_screen_t *scr)
{
    xcb_depth_iterator_t di = xcb_screen_allowed_depths_iterator(scr);
    for (; di.rem; xcb_depth_next(&di)) {
        xcb_visualtype_iterator_t vi = xcb_depth_visuals_iterator(di.data);
        for (; vi.rem; xcb_visualtype_next(&vi)) if (vi.data->visual_id == scr->root_visual) return vi.data;
    }
    return NULL;
}
static int run_window(int k)
{
    int sn; xcb_connection_t *c = xcb_connect(NULL, &sn);
    if (xcb_connection_has_error(c)) { fprintf(stderr, "abcview: cannot open the X display (use --png FILE to render without X)\n"); return 1; }
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(c));
    for (int i = 0; i < sn; i++) xcb_screen_next(&it);
    xcb_screen_t *scr = it.data;
    xcb_window_t win = xcb_generate_id(c);
    uint32_t vals[2] = { scr->white_pixel, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_KEY_PRESS | XCB_EVENT_MASK_STRUCTURE_NOTIFY };
    int W = 1280, H = 800;
    xcb_create_window(c, XCB_COPY_FROM_PARENT, win, scr->root, 0, 0, W, H, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, vals);
    const char *title = "abcview — OpenAI's abc paper";
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, win, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, strlen(title), title);
    xcb_intern_atom_reply_t *proto = xcb_intern_atom_reply(c, xcb_intern_atom(c, 1, 12, "WM_PROTOCOLS"), NULL);
    xcb_intern_atom_reply_t *del = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, 16, "WM_DELETE_WINDOW"), NULL);
    if (proto && del) xcb_change_property(c, XCB_PROP_MODE_REPLACE, win, proto->atom, XCB_ATOM_ATOM, 32, 1, &del->atom);
    xcb_map_window(c, win);
    xcb_flush(c);
    /* keycode -> keysym (first column) */
    const xcb_setup_t *setup = xcb_get_setup(c);
    xcb_get_keyboard_mapping_reply_t *km = xcb_get_keyboard_mapping_reply(c, xcb_get_keyboard_mapping(c, setup->min_keycode, setup->max_keycode - setup->min_keycode + 1), NULL);
    xcb_keysym_t *syms = km ? xcb_get_keyboard_mapping_keysyms(km) : NULL;
    int per = km ? km->keysyms_per_keycode : 0;
    xcb_visualtype_t *vis = find_visual(scr);
    cairo_surface_t *sf = cairo_xcb_surface_create(c, win, vis, W, H);
    int quit = 0;
    xcb_generic_event_t *ev;
    while (!quit && (ev = xcb_wait_for_event(c))) {
        int redraw = 0;
        switch (ev->response_type & 0x7f) {
        case XCB_EXPOSE: if (((xcb_expose_event_t *)ev)->count == 0) redraw = 1; break;
        case XCB_CONFIGURE_NOTIFY: {
            xcb_configure_notify_event_t *cf = (xcb_configure_notify_event_t *)ev;
            if (cf->width != W || cf->height != H) { W = cf->width; H = cf->height; cairo_xcb_surface_set_size(sf, W, H); redraw = 1; }
            break; }
        case XCB_KEY_PRESS: {
            xcb_key_press_event_t *kp = (xcb_key_press_event_t *)ev;
            xcb_keysym_t ks = syms ? syms[(kp->detail - setup->min_keycode) * per] : 0;
            if (ks == 'q' || ks == 0xff1b) quit = 1;
            else if (ks == 0xff53 || ks == ' ' || ks == 0xff56) { k = (k + 1) % NVIEWS; redraw = 1; }
            else if (ks == 0xff51 || ks == 0xff55) { k = (k + NVIEWS - 1) % NVIEWS; redraw = 1; }
            else if (ks >= '1' && ks <= '9' && ks - '1' < (unsigned)NVIEWS) { k = (int)(ks - '1'); redraw = 1; }
            else if (ks == '0' && NVIEWS >= 10) { k = 9; redraw = 1; }
            else if (ks == 's' && NVIEWS >= 11) { k = 10; redraw = 1; }
            else if (ks == 'm' && NVIEWS >= 12) { k = 11; redraw = 1; }
            else if (ks == 'l' && NVIEWS >= 13) { k = 12; redraw = 1; }
            else if (ks == 't') { g_rec = (g_rec + 1) % sv_nrecords; redraw = 1; }
            else if (ks == 'r') { g_seed = g_seed * 6364136223846793005ULL + 1442695040888963407ULL; redraw = 1; }
            break; }
        case XCB_CLIENT_MESSAGE:
            if (del && ((xcb_client_message_event_t *)ev)->data.data32[0] == del->atom) quit = 1;
            break;
        }
        free(ev);
        if (redraw) {
            cairo_t *cr = cairo_create(sf);
            cairo_push_group(cr);
            draw(cr, k, W, H);
            cairo_pop_group_to_source(cr); cairo_paint(cr);
            cairo_destroy(cr);
            cairo_surface_flush(sf);
            xcb_flush(c);
        }
    }
    cairo_surface_destroy(sf);
    free(km); free(proto); free(del);
    xcb_disconnect(c);
    return 0;
}

int main(int argc, char **argv)
{
    const char *png = NULL, *dir = NULL; int k = 0; double scale = 1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--png") && i + 1 < argc) png = argv[++i];
        else if (!strcmp(argv[i], "--all") && i + 1 < argc) dir = argv[++i];
        else if (!strcmp(argv[i], "--view") && i + 1 < argc) k = atoi(argv[++i]) - 1;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atof(argv[++i]);
        else if (!strcmp(argv[i], "--N") && i + 1 < argc) g_N = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) g_seed = strtoull(argv[++i], NULL, 10);
        else {
            printf("usage: abcview [--view K] [--N 200000] [--seed S]           open the window\n"
                   "       abcview --png FILE [--view K] [--scale S]         render one view without X\n"
                   "       abcview --all DIR [--scale S]                     render every view to DIR/view-K.png\n"
                   "views:\n");
            for (int j = 0; j < NVIEWS; j++) printf("  %2d  %s (%s)\n", j + 1, VIEWS[j].title, VIEWS[j].sect);
            return !strcmp(argv[i], "--help") || !strcmp(argv[i], "-h") ? 0 : 2;
        }
    }
    if (k < 0 || k >= NVIEWS) k = 0;
    if (g_N < 100 || g_N > 20000000) g_N = 200000;
    if (dir) {
        int ok = 1;
        for (int j = 0; j < NVIEWS; j++) { char f[1024]; snprintf(f, sizeof f, "%s/view-%02d.png", dir, j + 1); ok &= render_png(f, j, scale); }
        return !ok;
    }
    if (png) return !render_png(png, k, scale);
    return run_window(k);
}
