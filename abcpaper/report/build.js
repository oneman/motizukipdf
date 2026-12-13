#!/usr/bin/env node
/*
 * build.js — typeset local_saving.pdf, the report on the local saving (2.1) of OpenAI's
 * "The abc conjecture" (11 Dec 2026) at real triples, and write the data the movie uses.
 *
 * Every number in the report comes from abcp (abcpaper/abcp) through its --json output, run
 * here; nothing about a triple is typed in by hand. Source: local_saving.html, HTML with LaTeX
 * math between \( … \) and \[ … \] (KaTeX) and placeholders:
 *   {{key}}         a number, computed below
 *   {{svg:name}}    a figure drawn below
 *   {{table:name}}  a table built below
 *
 * Output: local_saving.pdf (US Letter, Chromium via Playwright), build/local_saving.html, and
 * data/*.json (the abcp output; ../movie/build.js reads them too).
 *
 * Usage:  make -C abcpaper && (cd abcpaper/report && npm ci) && node abcpaper/report/build.js [--html-only] [--reuse-data]
 */
'use strict';
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');

const HERE = __dirname, AP = path.resolve(HERE, '..');
const ABCP = path.join(AP, 'abcp');
const DATA = path.join(HERE, 'data'), BUILD = path.join(HERE, 'build');
const SRC_HTML = path.join(HERE, 'local_saving.html');
const OUT_HTML = path.join(BUILD, 'local_saving.html'), OUT_PDF = path.join(HERE, 'local_saving.pdf');
const NM = path.join(HERE, 'node_modules');
const HTML_ONLY = process.argv.includes('--html-only'), REUSE = process.argv.includes('--reuse-data');

function need(file, hint) { if (!fs.existsSync(file)) { console.error(`${path.relative(AP, file)} is missing: ${hint}`); process.exit(1); } }
need(ABCP, 'run `make -C abcpaper` first');
need(path.join(NM, 'katex'), 'run `npm ci` in abcpaper/report first');
const katex = require(path.join(NM, 'katex'));

/* ------------------------------------------------------------------ data from abcp */
fs.mkdirSync(DATA, { recursive: true });
function run(name, args) {
  const out = path.join(DATA, name + '.json');
  if (REUSE && fs.existsSync(out)) return JSON.parse(fs.readFileSync(out, 'utf8'));
  const t0 = Date.now();
  const txt = execFileSync(ABCP, [...args, '--json', out], { encoding: 'utf8', maxBuffer: 1 << 28 });
  fs.writeFileSync(path.join(DATA, name + '.txt'), txt);
  console.log(`abcp ${args.join(' ')}  (${((Date.now() - t0) / 1000).toFixed(1)} s)`);
  return JSON.parse(fs.readFileSync(out, 'utf8'));
}
const TOP = run('top1', ['saving', '2', '6436341']);
const NIT = run('nitaj', ['saving', '7^2*41^2*311^3', '11^16*13^2*79', '2*3^3*5^23*953']);
const PAPER = run('paper-regime', ['saving', '1', '2^1000000000000000', '3^630929753571457', '--hypothetical']);
const SW = run('sweep', ['sweep', '--top', '200']);
const ALL = run('sweep-all', ['sweep', '--q', '1.0', '--no-cross', '--top', '5']);
let SELF;
{
  const f = path.join(DATA, 'selftest.txt');
  if (!(REUSE && fs.existsSync(f))) fs.writeFileSync(f, execFileSync(ABCP, ['selftest'], { encoding: 'utf8' }));
  SELF = fs.readFileSync(f, 'utf8');
}
const nchk = Number((SELF.match(/bignum probes, (\d+) parameter sets/) || [])[1]);
if (!nchk || !/decomposition adds up: ok/.test(SELF)) { console.error('abcp selftest did not confirm the formula'); process.exit(1); }

/* ------------------------------------------------------------------ helpers */
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const fx = (x, n = 3) => (Number(x) < 0 ? '−' : '') + Math.abs(Number(x)).toFixed(n);
const sg = (x, n = 3) => (Number(x) < 0 ? '−' : '+') + Math.abs(Number(x)).toFixed(n);
function sci(x, n = 2) {
  if (!isFinite(x) || x < 0) return '—';
  if (x < 1e4) return x < 100 ? x.toFixed(1) : Math.round(x).toLocaleString('en-US');
  const [m, e] = Number(x).toExponential(n).split('e');
  return `${m}·10<sup>${Number(e)}</sup>`;
}
const pow10 = x => { const d = x / Math.LN10; return d < 15 ? sci(Math.exp(x), 2) : `10<sup>${d < 1e5 ? Math.round(d).toLocaleString('en-US') : sci(d, 1)}</sup>`; };
/* names arrive as "2 + 3^10·109 = 23^5": typeset exponents */
const nm = s => esc(s).replace(/\^(\d+)/g, '<sup>$1</sup>').replace(/ = /, ' = ').replace(/ ~ /, ' ≈ ');
const median = a => { const b = [...a].sort((x, y) => x - y); return b.length ? b[Math.floor(b.length / 2)] : NaN; };

/* palette (dataviz reference, light) */
const P = {
  ink: '#191919', ink2: '#666666', grid: '#e7e7e7', axis: '#c2c2c2', surf: '#ffffff',
  blue: '#257de0', orange: '#f47230', aqua: '#00b894', violet: '#6a4ce2', red: '#ec4647', green: '#008a17',
  blue2: '#9dc8f7', blueD: '#1757ac',
};
const FONT = "Inter, 'DejaVu Sans', sans-serif";
const svgWrap = (w, h, body, label) => `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}" width="100%" role="img" aria-label="${esc(label)}" style="font-family:${FONT};font-variant-numeric:tabular-nums">${body}</svg>`;
const T = (x, y, s, o = {}) => `<text x="${x.toFixed(1)}" y="${y.toFixed(1)}" font-size="${o.size || 11}" fill="${o.fill || P.ink2}" text-anchor="${o.anchor || 'start'}"${o.weight ? ` font-weight="${o.weight}"` : ''}${o.rot ? ` transform="rotate(${o.rot} ${x.toFixed(1)} ${y.toFixed(1)})"` : ''}>${s}</text>`;
const L = (x1, y1, x2, y2, c, w = 1, dash) => `<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="${c}" stroke-width="${w}"${dash ? ` stroke-dasharray="${dash}"` : ''}/>`;
const R = (x, y, w, h, f, o = {}) => `<rect x="${x.toFixed(1)}" y="${y.toFixed(1)}" width="${Math.max(0, w).toFixed(1)}" height="${Math.max(0, h).toFixed(1)}" fill="${f}"${o.rx ? ` rx="${o.rx}"` : ''}${o.stroke ? ` stroke="${o.stroke}" stroke-width="${o.sw || 1}"` : ''}/>`;
const C = (x, y, r, f, o = {}) => `<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="${r}" fill="${f}"${o.stroke ? ` stroke="${o.stroke}" stroke-width="${o.sw || 1}"` : ''}${o.op ? ` fill-opacity="${o.op}"` : ''}/>`;
const lin = (d0, d1, r0, r1) => v => r0 + (v - d0) / (d1 - d0) * (r1 - r0);

/* ------------------------------------------------------------------ numbers */
const B = TOP.best, RC = TOP.recipe, H = TOP.H;
const recs = SW.rows.filter(r => r.record), hits = SW.rows.filter(r => !r.record);
const nHold = SW.rows.filter(r => r.holds).length, nNeg = SW.rows.filter(r => r.ok_max && r.best < 0).length;
const allHold = ALL.rows.filter(r => r.holds).length, allNeg = ALL.rows.filter(r => r.ok_max && r.best < 0).length;
const bestRow = SW.rows.reduce((a, r) => (r.ok_max && r.best < a.best ? r : a), { best: Infinity });
const over = SW.rows.map(r => (r.best - r.heur) * r.H);        // overheads in nats at the best choice
const hFree = SW.rows.map(r => r.H_free).filter(x => x > 0), hRec = SW.rows.map(r => r.H_recipe).filter(x => x > 0);
const recMin = Math.min(...SW.rows.filter(r => r.recipe !== null).map(r => r.recipe));
const n42 = SW.rows.filter(r => r.H_42 !== undefined).length, h42 = SW.rows.filter(r => r.recipe_at_42_holds).length;
const worst42 = Math.max(...SW.rows.filter(r => r.H_42 !== undefined).map(r => r.recipe_at_42 + r.eta / 4));
const pinf = PAPER.best && PAPER.recipe ? PAPER.recipe : null;
const paperBound47 = PAPER.H * (0.5 + 3 * PAPER.recipe.eps) + PAPER.logA[0] / 2;
const crossRec = (RC.d_empty / 1) / (((1 - 1 / TOP.q) / 2) - TOP.eta / 4);   // back-of-envelope H*rec

const V = {
  H: fx(H, 3), R: fx(TOP.R, 3), q: fx(TOP.q, 4), eta: fx(TOP.eta, 1), etamax: fx(TOP.eta_max, 3), target: fx(-TOP.eta / 4 * H, 3), targetH: fx(-TOP.eta / 4, 3),
  heur: fx(B.heur, 3), heurH: fx(B.heur / H, 3), hr2: fx((H - TOP.R) / 2, 3),
  bestE: B.E, bestb: B.b, bestk: B.k, bestTot: sg(B.total, 3), bestNu: sg(B.nu, 3), bestEmpty: fx(B.d_empty, 3), bestPartial: fx(B.d_partial, 3), bestNorm: fx(B.d_norm, 3), bestGroup: fx(B.d_group, 3),
  bestNempty: B.nempty, bestMax: fx(B.maxinf / H, 3), bestOver: fx(B.total - B.heur, 2),
  recE: RC.E.toLocaleString('en-US'), recU0: sci(RC.U0, 4), recK: sci(RC.k, 4), recNempty: RC.nempty.toLocaleString('en-US'), recNE3: (3 * RC.E).toLocaleString('en-US'), recEmptyH: sci(RC.d_empty / H, 3), recNu: sci(RC.nu, 3), recFin: fx(RC.fin / H, 3), recEmpty: sci(RC.d_empty, 3),
  recMaxH: sci(RC.maxinf / H, 3),
  nchk,
  nSweep: SW.rows.length, nRec: recs.length, nHits: hits.length, sweepN: SW.N.toLocaleString('en-US'), sweepQ: SW.qmin, nHold, nNeg,
  nAll: ALL.rows.length, allHold, allNeg, allN: ALL.N.toLocaleString('en-US'),
  bestRowName: nm(bestRow.name), bestRowNu: sg(bestRow.best, 4), bestRowH: fx(bestRow.H, 2), bestRowE: bestRow.E, bestRowTarget: fx(bestRow.target, 3),
  overMin: fx(Math.min(...over), 1), overMed: fx(median(over), 1), overMax: fx(Math.max(...over), 1),
  recMin: sci(recMin, 2),
  hFreeMin: fx(Math.min(...hFree), 0), hFreeMax: Math.round(Math.max(...hFree)).toLocaleString('en-US'), hFreeMed: fx(median(hFree), 0),
  cFreeMin: pow10(Math.min(...hFree)), cFreeMax: pow10(Math.max(...hFree)),
  hRecMin: sci(Math.min(...hRec), 2), hRecMax: sci(Math.max(...hRec), 2), hRecMed: sci(median(hRec), 2),
  H42: sci(SW.H42, 2), c42: pow10(SW.H42), d42: sci(SW.H42 / Math.LN10, 1), n42, h42, slack42: fx(-worst42, 3),
  topNeg: fx(TOP.cross.H_neg, 1), topFree: fx(TOP.cross.H_free, 1), topFreeE: TOP.cross.free_E, topRec: sci(TOP.cross.H_recipe, 3), topRecEst: sci(crossRec, 3),
  cTopNeg: pow10(TOP.cross.H_neg), cTopFree: pow10(TOP.cross.H_free), cTopRec: pow10(TOP.cross.H_recipe),
  ratio42: sci(SW.H42 / TOP.cross.H_recipe, 1),
  pNu: fx(PAPER.recipe.nu, 4), pInf: fx(Math.min(...PAPER.recipe.inf) / PAPER.H, 4), pBound: fx(paperBound47 / PAPER.H, 4), pBestNu: fx(PAPER.best.nu, 4), pH: sci(PAPER.H, 3),
  nitNu: sg(NIT.best.nu, 4), nitFree: fx(NIT.cross.H_free, 1),
  T1: fx(TOP.T[0].nu, 3), T10: fx(TOP.T.find(t => t.T === 10).nu, 3), T1000: fx(TOP.T.find(t => t.T === 1000).nu, 3), Tlim: fx(TOP.T.find(t => t.T === 0).nu, 3),
  emptyCostC: fx(0.5 * Math.LN2, 3),
};

/* ------------------------------------------------------------------ figures */
const S = {};

/* 1. the decomposition of the sum at the best choice for 2 + 3^10·109 = 23^5, as a waterfall */
{
  const w = 640, h = 300, x0 = 54, x1 = w - 12, y0 = 18, y1 = h - 54;
  const items = [
    ['heuristic', '(R − log B)/2', B.heur], ['empty factors', `${B.nempty} digits`, B.d_empty], ['top digits', 'part empty', B.d_partial],
    ['log b', 'T spare degrees', B.d_norm], ['E-grouping', 'loss at p | abc', B.d_group], ['ε, size', 'and rounding', B.d_size + B.d_efin + B.d_rfin + B.d_rinf],
  ];
  let cum = 0; const bars = items.map(([a, b, v]) => { const s = cum; cum += v; return [a, b, v, s, cum]; });
  const lo = -3.6, hi = 3.8, y = lin(lo, hi, y1, y0), bw = (x1 - x0) / (items.length + 1);
  let g = '';
  for (let v = -3; v <= 3; v += 1) { g += L(x0, y(v), x1, y(v), v === 0 ? P.axis : P.grid); g += T(x0 - 6, y(v) + 4, (v > 0 ? '+' : v < 0 ? '−' : '') + Math.abs(v), { anchor: 'end' }); }
  g += T(14, (y0 + y1) / 2, 'nats per unit T', { rot: -90, anchor: 'middle' });
  bars.forEach(([a, b, v, s, e], i) => {
    const X = x0 + bw * i + bw * 0.18, W = bw * 0.64, top = y(Math.max(s, e)), ht = Math.max(1.5, Math.abs(y(s) - y(e)));
    g += R(X, top, W, ht, v < 0 ? P.blue : P.red, { rx: 2 });
    if (i < bars.length) g += L(X + W, y(e), X + W + bw * 0.36, y(e), P.axis, 1, '2 2');
    g += T(X + W / 2, (v < 0 ? y(s) + ht : top) + (v < 0 ? 13 : -5), sg(v, 2), { anchor: 'middle', fill: P.ink });
    g += T(X + W / 2, y1 + 16, a, { anchor: 'middle', fill: P.ink }); g += T(X + W / 2, y1 + 29, b, { anchor: 'middle' });
  });
  const X = x0 + bw * items.length + bw * 0.18, W = bw * 0.64;
  g += R(X, y(Math.max(0, B.total)), W, Math.abs(y(B.total) - y(0)), P.ink, { rx: 2 });
  g += T(X + W / 2, y(B.total) - 5, sg(B.total, 2), { anchor: 'middle', fill: P.ink, weight: 700 });
  g += T(X + W / 2, y1 + 16, 'the sum', { anchor: 'middle', fill: P.ink, weight: 700 }); g += T(X + W / 2, y1 + 29, 'exact', { anchor: 'middle' });
  const tg = -TOP.eta / 4 * H;
  g += L(x0, y(tg), x1, y(tg), P.violet, 1.5, '5 3');
  g += T(x1 - 4, y(tg) + 14, `needed by (2.1): ≤ −ηH/4 = ${fx(tg, 2)}`, { anchor: 'end', fill: P.violet });
  S.waterfall = svgWrap(w, h, g, 'Waterfall: the exact sum in (2.1) at the best E and b for 2 + 3^10·109 = 23^5');
}

/* 2. heat map of the margin over E and the base b */
{
  const cells = TOP.grid.filter(c => c.E <= 16);
  const bases = [...new Set(cells.map(c => c.b))].sort((a, b) => b - a);   // left: b = c
  const Es = [...new Set(cells.map(c => c.E))].sort((a, b) => a - b);
  const w = 640, h = 330, x0 = 64, y0 = 30, gw = 470, gh = 240, cw = gw / bases.length, ch = gh / Es.length;
  const zeta = TOP.eta / 4;
  const col = m => {     // diverging: blue where (2.1) holds (m <= 0), red where it fails; grey midpoint
    const mix = (a, b, t) => '#' + [0, 2, 4].map(i => Math.round(parseInt(a.substr(i + 1, 2), 16) * (1 - t) + parseInt(b.substr(i + 1, 2), 16) * t).toString(16).padStart(2, '0')).join('');
    if (m <= 0) return mix('#efefef', '#1757ac', Math.min(1, -m / 0.15));
    return mix('#efefef', '#b3261e', Math.min(1, Math.log10(1 + m / 0.02) / Math.log10(1 + 100 / 0.02)));
  };
  let g = '';
  for (const c of cells) {
    const i = bases.indexOf(c.b), j = Es.indexOf(c.E), X = x0 + i * cw, Y = y0 + j * ch;
    g += R(X + 1, Y + 1, cw - 2, ch - 2, col(c.nu + zeta));
    if (!c.ok_max) g += L(X + cw / 2 - 3, Y + ch / 2 - 3, X + cw / 2 + 3, Y + ch / 2 + 3, '#ffffff', 1) + L(X + cw / 2 + 3, Y + ch / 2 - 3, X + cw / 2 - 3, Y + ch / 2 + 3, '#ffffff', 1);
  }
  const bi = bases.indexOf(B.b), bj = Es.indexOf(B.E);
  g += R(x0 + bi * cw + 1, y0 + bj * ch + 1, cw - 2, ch - 2, 'none', { stroke: P.ink, sw: 2 });
  Es.forEach((E, j) => { g += T(x0 - 6, y0 + j * ch + ch / 2 + 4, E, { anchor: 'end' }); });
  bases.forEach((b, i) => { g += T(x0 + i * cw + cw / 2 + 3, y0 + gh + 10, b < 1e5 ? b : Number(b).toExponential(1).replace('e+', 'e'), { anchor: 'end', rot: -40, size: 10 }); });
  g += T(x0 + gw / 2, h - 8, 'base b = ⌈c^(1/k)⌉ (left: k = 1, b = c; right: b = 2)', { anchor: 'middle', fill: P.ink });
  g += T(18, y0 + gh / 2, 'E', { anchor: 'middle', fill: P.ink, weight: 700 });
  /* key */
  const kx = x0 + gw + 28, ky = y0 + 4, kh = 200;
  const ms = [-0.15, -0.1, -0.05, 0, 0.02, 0.1, 0.5, 2, 10, 100];
  for (let i = 0; i < 100; i++) { const t = i / 99, m = t < 0.25 ? -0.15 + t / 0.25 * 0.15 : 0.02 * (Math.pow(1 + 100 / 0.02, (t - 0.25) / 0.75) - 1); g += R(kx, ky + kh - (i + 1) * kh / 100, 14, kh / 100 + 0.5, col(m)); }
  [[-0.15, 0], [0, 0.25], [0.1, null], [1, null], [10, null], [100, 1]].forEach(([m, t]) => {
    const tt = t !== null ? t : 0.25 + 0.75 * Math.log(1 + m / 0.02) / Math.log(1 + 100 / 0.02);
    const Y = ky + kh - tt * kh; g += L(kx + 14, Y, kx + 18, Y, P.ink2); g += T(kx + 21, Y + 4, (m > 0 ? '+' : m < 0 ? '−' : '') + Math.abs(m), { size: 10 });
  });
  g += T(kx - 2, ky - 10, 'margin / H', { fill: P.ink, size: 10.5 });
  g += T(kx - 2, ky + kh + 16, 'blue: holds', { size: 10 }); g += T(kx - 2, ky + kh + 29, 'red: fails', { size: 10 });
  g += T(kx - 2, ky + kh + 42, '×: 3H bound fails', { size: 10 });
  S.heatmap = svgWrap(w, h, g, 'Heat map of the margin over E and the base b for 2 + 3^10·109 = 23^5');
}

/* 3. small multiples: the sum against b, E and T */
{
  const w = 640, h = 210, pw = 168, ph = 130, gap = 46, top = 26;
  const rowE = TOP.grid.filter(c => c.E === B.E).sort((a, b) => a.k - b.k);
  const perE = []; for (let E = 2; E <= 20; E++) {
    const cs = TOP.grid.filter(c => c.E === E); if (!cs.length) continue;
    const ok = cs.filter(c => c.ok_max), pick = (ok.length ? ok : cs).reduce((a, c) => (c.nu < a.nu ? c : a));
    perE.push([E, pick.nu, ok.length > 0]);
  }
  const Ts = TOP.T.filter(t => t.T > 0);
  const panel = (i, title, xs, ys, xl, xlog, ylo, yhi, marks, xticks) => {
    const X0 = 34 + i * (pw + gap), x = xlog ? (v => X0 + (Math.log10(v) - Math.log10(xs[0])) / (Math.log10(xs[xs.length - 1]) - Math.log10(xs[0])) * pw) : lin(xs[0], xs[xs.length - 1], X0, X0 + pw);
    const y = lin(ylo, yhi, top + ph, top);
    let g = T(X0, top - 10, title, { fill: P.ink, weight: 600, size: 11 });
    const st = yhi - ylo > 4 ? 1 : 0.5;
    for (let v = Math.ceil(ylo / st) * st; v <= yhi + 1e-9; v += st) { g += L(X0, y(v), X0 + pw, y(v), Math.abs(v) < 1e-9 ? P.axis : P.grid); g += T(X0 - 5, y(v) + 4, (v > 0 ? '+' : v < 0 ? '−' : '') + Math.abs(v).toFixed(st < 1 ? 1 : 0), { anchor: 'end', size: 10 }); }
    g += L(X0, y(-TOP.eta / 4), X0 + pw, y(-TOP.eta / 4), P.violet, 1.2, '4 3');
    xticks.forEach(([v, s]) => { g += T(x(v), top + ph + 14, s, { anchor: 'middle', size: 10 }); });
    g += T(X0 + pw / 2, top + ph + 30, xl, { anchor: 'middle', size: 10.5, fill: P.ink });
    const pts = xs.map((v, k) => [x(v), y(Math.min(yhi, ys[k]))]);
    g += `<polyline points="${pts.map(p => p.map(q => q.toFixed(1)).join(',')).join(' ')}" fill="none" stroke="${P.blue}" stroke-width="2"/>`;
    pts.forEach((p, k) => { g += C(p[0], p[1], marks && !marks[k] ? 2.5 : 3.2, marks && !marks[k] ? '#ffffff' : P.blue, marks && !marks[k] ? { stroke: P.blue, sw: 1.3 } : {}); });
    return g;
  };
  let g = '';
  g += panel(0, `(a) base b, at E = ${B.E}`, rowE.map(c => c.k), rowE.map(c => c.nu), 'k, so b = ⌈c^(1/k)⌉ falls to 2', false, -0.5, 2.5, null, [[1, '1'], [8, '8'], [16, '16'], [rowE[rowE.length - 1].k, String(rowE[rowE.length - 1].k)]]);
  const ymaxE = Math.ceil(Math.max(...perE.map(p => p[1])));
  g += panel(1, '(b) E, each at its best b', perE.map(p => p[0]), perE.map(p => p[1]), 'E (hollow: 3H bound fails)', false, -0.5, Math.max(2.5, ymaxE), perE.map(p => p[2]), [[2, '2'], [8, '8'], [14, '14'], [20, '20']]);
  g += panel(2, `(c) T, at E = ${B.E}, b = ${B.b}`, Ts.map(t => t.T), Ts.map(t => t.nu), 'T (log scale)', true, -0.5, 1.0, null, [[1, '1'], [100, '10²'], [1e5, '10⁵']]);
  S.scans = svgWrap(w, h, g, 'The sum per unit TH against the base b, against E, and against T');
}

/* 4. every triple: the best sum against H, with the heuristic */
{
  const w = 640, h = 330, x0 = 56, x1 = w - 14, y0 = 16, y1 = h - 44, Hmax = 50, ylo = -0.45, yhi = 1.25;
  const x = lin(0, Hmax, x0, x1), y = lin(ylo, yhi, y1, y0);
  let g = '';
  for (let v = -0.4; v <= 1.2 + 1e-9; v += 0.2) { const vv = Math.round(v * 10) / 10; g += L(x0, y(vv), x1, y(vv), Math.abs(vv) < 1e-9 ? P.axis : P.grid); g += T(x0 - 6, y(vv) + 4, (vv > 0 ? '+' : vv < 0 ? '−' : '') + Math.abs(vv).toFixed(1), { anchor: 'end' }); }
  for (let v = 0; v <= Hmax; v += 10) g += T(x(v), y1 + 16, v, { anchor: 'middle' });
  g += T((x0 + x1) / 2, y1 + 34, 'H = log c', { anchor: 'middle', fill: P.ink });
  g += T(14, (y0 + y1) / 2, 'sum / (T H) at the best E and b', { rot: -90, anchor: 'middle' });
  const rows = ALL.rows;
  for (const r of rows.filter(r => !r.record)) g += C(x(r.H), y(Math.min(r.best, yhi - 0.01)), 1.8, P.blue, { op: 0.55 });
  for (const r of rows.filter(r => r.record)) { g += L(x(r.H), y(r.heur), x(r.H), y(r.best), P.orange, 1); g += C(x(r.H), y(r.heur), 3.2, '#ffffff', { stroke: P.orange, sw: 1.4 }); g += C(x(r.H), y(r.best), 4, P.orange, { stroke: '#ffffff', sw: 1.5 }); }
  g += L(x0, y(-0.075), x1, y(-0.075), P.violet, 1.5, '5 3');
  /* legend, top right */
  const lx = x(27), ly = y0 + 14;
  g += R(lx - 8, ly - 12, x1 - lx + 4, 70, '#ffffff', { stroke: P.grid });
  g += C(lx, ly - 4, 4, P.orange); g += T(lx + 9, ly, '13 record triples, exact sum at best E, b', { fill: P.ink, size: 10.5 });
  g += C(lx, ly + 12, 3.2, '#ffffff', { stroke: P.orange, sw: 1.4 }); g += T(lx + 9, ly + 16, 'the same records: heuristic (R − log B)/2H', { fill: P.ink, size: 10.5 });
  g += C(lx, ly + 28, 2, P.blue); g += T(lx + 9, ly + 32, `${rows.length - recs.length} abc hits, c ≤ 10⁶ (all qualities)`, { fill: P.ink, size: 10.5 });
  g += L(lx - 5, ly + 44, lx + 5, ly + 44, P.violet, 1.5, '4 2'); g += T(lx + 9, ly + 48, 'needed at η = 0.3 (less at lower quality)', { fill: P.ink, size: 10.5 });
  S.scatter = svgWrap(w, h, g, 'Scatter: the best sum per unit TH at 1,280 real triples');
}

/* 5. the top shape scaled up: best and recipe against H */
{
  const w = 640, h = 300, x0 = 56, x1 = w - 14, y0 = 16, y1 = h - 44, xlo = 1, xhi = 16, ylo = -0.3, yhi = 0.6;
  const x = v => lin(xlo, xhi, x0, x1)(Math.log10(v)), y = lin(ylo, yhi, y1, y0);
  let g = '';
  for (let v = -0.2; v <= 0.6 + 1e-9; v += 0.2) { const vv = Math.round(v * 10) / 10; g += L(x0, y(vv), x1, y(vv), Math.abs(vv) < 1e-9 ? P.axis : P.grid); g += T(x0 - 6, y(vv) + 4, (vv > 0 ? '+' : vv < 0 ? '−' : '') + Math.abs(vv).toFixed(1), { anchor: 'end' }); }
  for (let e = 1; e <= 16; e += 3) g += T(x(10 ** e), y1 + 16, `10<tspan dy="-4" font-size="8">${e}</tspan>`, { anchor: 'middle' });
  g += T((x0 + x1) / 2, y1 + 34, 'H = log c (log scale): the shape of 2 + 3¹⁰·109 = 23⁵ with every log p multiplied by λ', { anchor: 'middle', fill: P.ink });
  g += T(14, (y0 + y1) / 2, 'sum / (T H)', { rot: -90, anchor: 'middle' });
  g += L(x0, y(-TOP.eta / 4), x1, y(-TOP.eta / 4), P.violet, 1.5, '5 3');
  g += T(x1 - 4, y(-TOP.eta / 4) - 5, 'needed: −η/4', { anchor: 'end', fill: P.violet });
  const lim = -(1 - 1 / TOP.q) / 2; g += L(x0, y(lim), x1, y(lim), P.ink2, 1, '2 3');
  g += T(x(10 ** 2.6), y(lim) + 15, `heuristic limit (R − H)/2H = ${fx(lim, 3)}`, { anchor: 'start' });
  const path = (key) => { const pts = TOP.curve.filter(p => p[key] !== null && p.H >= 10 ** xlo).map(p => [x(p.H), y(Math.max(ylo, Math.min(yhi + 0.03, p[key])))]); return pts.map((p, i) => (i ? 'L' : 'M') + p[0].toFixed(1) + ' ' + p[1].toFixed(1)).join(' '); };
  g += `<clipPath id="cp5"><rect x="${x0}" y="${y0}" width="${x1 - x0}" height="${y1 - y0}"/></clipPath>`;
  g += `<g clip-path="url(#cp5)"><path d="${path('best')}" fill="none" stroke="${P.blue}" stroke-width="2.2"/><path d="${path('recipe')}" fill="none" stroke="${P.orange}" stroke-width="2.2"/></g>`;
  const marks = [[H, 'this triple', P.ink], [TOP.cross.H_free, '(2.1), best E, b', P.blue], [TOP.cross.H_recipe, '(2.1), recipe', P.orange], [TOP.cross.H_42, '(4.2)', P.red]];
  marks.forEach(([v, s, c], i) => { g += L(x(v), y0, x(v), y1, c, 1, '3 3'); g += T(x(v) + 4, i === 0 ? y1 - 6 : y0 + 10, s, { fill: c, size: 10.5, weight: 600 }); });
  g += T(x(10 ** 2.2), y(0.45), 'best E ≤ 40 and b', { fill: P.ink, size: 11 }); g += C(x(10 ** 2.2) - 8, y(0.45) - 4, 3.5, P.blue);
  g += T(x(10 ** 8.3), y(0.45), 'paper’s recipe, E = ⌈3000/η⌉', { fill: P.ink, size: 11 }); g += C(x(10 ** 8.3) - 8, y(0.45) - 4, 3.5, P.orange);
  S.curve = svgWrap(w, h, g, 'The sum per unit TH as the shape of the top triple is scaled up');
}

/* 6. the height ladder for the 13 record shapes */
{
  const rr = recs.slice().sort((a, b) => b.q - a.q);
  const w = 640, rowh = 19, top = 30, h = top + rr.length * rowh + 50, x0 = 236, x1 = w - 14, xlo = 0.5, xhi = 15.5;
  const x = v => lin(xlo, xhi, x0, x1)(Math.log10(v));
  let g = '';
  for (let e = 1; e <= 15; e += 2) { g += L(x(10 ** e), top - 6, x(10 ** e), top + rr.length * rowh, P.grid); g += T(x(10 ** e), top + rr.length * rowh + 14, `10<tspan dy="-4" font-size="8">${e}</tspan>`, { anchor: 'middle' }); }
  g += T((x0 + x1) / 2, top + rr.length * rowh + 32, 'H = log c (log scale), the same shape scaled up', { anchor: 'middle', fill: P.ink });
  rr.forEach((r, i) => {
    const Y = top + i * rowh + rowh / 2;
    g += T(x0 - 8, Y + 4, nm(r.name).replace(/<sup>/g, '<tspan baseline-shift="super" font-size="6.8">').replace(/<\/sup>/g, '</tspan>'), { anchor: 'end', size: 9, fill: P.ink });
    g += L(x(r.H), Y, x(r.H_42), Y, P.grid, 1);
    g += C(x(r.H), Y, 3.6, P.ink);
    if (r.H_free > 0) g += C(x(r.H_free), Y, 3.6, P.blue);
    if (r.H_recipe > 0) g += C(x(r.H_recipe), Y, 3.6, P.orange);
    g += R(x(r.H_42) - 1, Y - 5, 2.4, 10, P.red);
  });
  const ly = 12; let lx = x0;
  [['real H', P.ink, 'c'], ['(2.1), best E, b', P.blue, 'c'], ['(2.1), paper’s recipe', P.orange, 'c'], ['(4.2)', P.red, 'r']].forEach(([s, c, k]) => {
    g += k === 'c' ? C(lx, ly - 4, 3.6, c) : R(lx - 1, ly - 9, 2.4, 10, c); g += T(lx + 8, ly, s, { fill: P.ink, size: 10.5 }); lx += 26 + s.length * 5.6;
  });
  S.ladder = svgWrap(w, h, g, 'The height ladder for the 13 record shapes');
}

/* 7. H* against quality for the 113 triples */
{
  const w = 640, h = 250, x0 = 60, x1 = w - 14, y0 = 14, y1 = h - 44, qlo = 1.2, qhi = 1.65, ylo = 1.5, yhi = 3.6;
  const x = lin(qlo, qhi, x0, x1), y = v => lin(ylo, yhi, y1, y0)(Math.log10(v));
  let g = '';
  for (let e = 2; e <= 3.5; e += 0.5) { const v = 10 ** e; g += L(x0, y(v), x1, y(v), P.grid); g += T(x0 - 6, y(v) + 4, Math.round(v).toLocaleString('en-US'), { anchor: 'end' }); }
  for (let q = 1.2; q <= 1.65 + 1e-9; q += 0.05) g += T(x(q), y1 + 16, q.toFixed(2), { anchor: 'middle' });
  g += T((x0 + x1) / 2, y1 + 34, 'quality q = log c / log rad(abc)', { anchor: 'middle', fill: P.ink });
  g += T(14, (y0 + y1) / 2, 'H* (log scale)', { rot: -90, anchor: 'middle' });
  for (const r of SW.rows) if (r.H_free > 0) g += C(x(r.q), y(Math.min(10 ** yhi, r.H_free)), r.record ? 4 : 2.6, r.record ? P.orange : P.blue, r.record ? { stroke: '#ffffff', sw: 1.2 } : { op: 0.7 });
  g += C(x1 - 190, y0 + 8, 4, P.orange); g += T(x1 - 182, y0 + 12, 'record triples', { fill: P.ink, size: 10.5 });
  g += C(x1 - 95, y0 + 8, 2.6, P.blue); g += T(x1 - 88, y0 + 12, `hits, c ≤ 10⁶`, { fill: P.ink, size: 10.5 });
  S.qstar = svgWrap(w, h, g, 'Crossover height H* against quality');
}

/* ------------------------------------------------------------------ tables */
const TB = {};
{
  const rows = [
    ['heuristic \\((R-\\log B)/2\\)', B.heur, RC.heur],
    ['\\(\\varepsilon\\) share of \\(\\mu_1\\), size terms', B.d_size, RC.d_size],
    ['empty factors \\(G_{\\ell e}=1\\)', B.d_empty, RC.d_empty],
    ['room in the top digits of \\(G_{\\ell e}>1\\)', B.d_partial, RC.d_partial],
    ['\\(\\log b\\): the \\(T\\) spare degrees in \\(L_\\ell\\)', B.d_norm, RC.d_norm],
    ['E-grouping loss at \\(p\\mid abc\\)', B.d_group, RC.d_group],
    ['\\(2\\varepsilon e\\) in \\(b_e\\)', B.d_efin, RC.d_efin],
  ];
  const f = v => (Math.abs(v) < 1e5 ? sg(v, 3) : (v < 0 ? '−' : '+') + sci(Math.abs(v), 3));
  TB.decomp = `<table class="num"><thead><tr><th>per unit \\(T\\), in nats</th><th>best \\(E={{bestE}},\\ b={{bestb}}\\)</th><th>recipe \\(E={{recE}},\\ b=2\\)</th></tr></thead><tbody>` +
    rows.map(r => `<tr><td>${r[0]}</td><td>${f(r[1])}</td><td>${f(r[2])}</td></tr>`).join('') +
    `<tr class="sum"><td>the sum \\(\\sum_v \\min_\\ell \\log\\|S_\\ell\\|_v\\,/T\\)</td><td>${f(B.total)}</td><td>${f(RC.total)}</td></tr>` +
    `<tr><td>needed by (2.1): \\(\\le -\\eta H/4\\)</td><td>${f(B.target)}</td><td>${f(RC.target)}</td></tr>` +
    `<tr><td>\\(\\max_\\ell \\log\\|S_\\ell\\|_\\infty/T\\) (needs \\(\\le 3H = ${fx(3 * H, 2)}\\))</td><td>${f(B.maxinf)}</td><td>${f(RC.maxinf)}</td></tr></tbody></table>`;
}
const rowCells = r => [nm(r.name), fx(r.H, 2), fx(r.q, 4), fx(r.eta, 3), r.recipe === null ? '—' : sci(r.recipe, 2), `${sg(r.best, 3)} <span class="soft">(${r.E}, ${r.b})</span>`, fx(-r.eta / 4, 3), r.H_free > 0 ? sci(r.H_free) : '—', r.H_recipe > 0 ? sci(r.H_recipe, 2) : '—'];
const head = '<tr><th>triple</th><th>\\(H\\)</th><th>\\(q\\)</th><th>\\(\\eta\\)</th><th>recipe</th><th>best \\((E,b)\\)</th><th>needed</th><th>\\(H^*\\)</th><th>\\(H^*_{\\rm rec}\\)</th></tr>';
TB.records = `<table class="num small"><thead>${head}</thead><tbody>` + recs.map(r => `<tr>${rowCells(r).map(c => `<td>${c}</td>`).join('')}</tr>`).join('') + '</tbody></table>';
TB.all = `<table class="num tiny"><thead>${head}</thead><tbody>` + SW.rows.map(r => `<tr${r.record ? ' class="rec"' : ''}>${rowCells(r).map(c => `<td>${c}</td>`).join('')}</tr>`).join('') + '</tbody></table>';

/* ------------------------------------------------------------------ assemble */
let html = fs.readFileSync(SRC_HTML, 'utf8');
html = html.replace(/<!--[\s\S]*?-->/g, '');
html = html.replace(/\{\{table:(\w+)\}\}/g, (m, k) => { if (!(k in TB)) { console.error(`unknown table ${m}`); process.exit(1); } return TB[k]; });
html = html.replace(/\{\{(\w+)\}\}/g, (m, k) => { if (!(k in V)) { console.error(`unknown placeholder ${m}`); process.exit(1); } return String(V[k]); });
const unent = s => s.replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&amp;/g, '&');
const tex = (s, displayMode) => katex.renderToString(unent(s), { displayMode, throwOnError: true, strict: 'ignore', output: 'html' });
html = html.replace(/\\\[([\s\S]+?)\\\]/g, (m, s) => tex(s, true));
html = html.replace(/\\\(([\s\S]+?)\\\)/g, (m, s) => tex(s, false));
html = html.replace(/\{\{svg:(\w+)\}\}/g, (m, k) => { if (!(k in S)) { console.error(`unknown figure ${m}`); process.exit(1); } return S[k]; });

const fileURL = p => 'file://' + p.split(path.sep).map(encodeURIComponent).join('/');
const katexDist = path.join(NM, 'katex', 'dist');
const katexCSS = fs.readFileSync(path.join(katexDist, 'katex.min.css'), 'utf8').replace(/url\(fonts\//g, `url(${fileURL(path.join(katexDist, 'fonts'))}/`);
const fontCSS = (pkg, weights) => { const dir = path.join(NM, '@fontsource', pkg);
  return weights.map(w => fs.readFileSync(path.join(dir, `${w}.css`), 'utf8').replace(/url\(\.\/files\//g, `url(${fileURL(path.join(dir, 'files'))}/`)).join('\n'); };
html = html.replace('</head>', `<style>${katexCSS}\n${fontCSS('source-serif-4', ['400', '400-italic', '600', '700'])}\n${fontCSS('inter', ['400', '600', '700'])}</style>\n</head>`);

fs.mkdirSync(BUILD, { recursive: true });
fs.writeFileSync(OUT_HTML, html);
console.log(`wrote ${path.relative(AP, OUT_HTML)}`);
if (HTML_ONLY) process.exit(0);

(async () => {
  const { chromium } = require('playwright');
  const browser = await chromium.launch();
  const page = await browser.newPage();
  await page.goto(fileURL(OUT_HTML), { waitUntil: 'networkidle' });
  await page.evaluate(() => document.fonts.ready);
  const footer = `<div style="width:100%;font:8px 'Source Serif 4',serif;color:#8a8a8a;padding:0 17mm;display:flex;justify-content:space-between">
    <span>The local saving (2.1) at real triples · abcpaper, computed by abcp</span>
    <span><span class="pageNumber"></span> / <span class="totalPages"></span></span></div>`;
  await page.pdf({
    path: OUT_PDF, format: 'Letter', printBackground: true, preferCSSPageSize: true,
    displayHeaderFooter: true, headerTemplate: '<span></span>', footerTemplate: footer,
    margin: { top: '16mm', bottom: '18mm', left: '17mm', right: '17mm' },
  });
  await browser.close();
  console.log(`wrote ${path.relative(AP, OUT_PDF)}`);
})();
