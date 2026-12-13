#!/usr/bin/env node
/*
 * scripts/infographic/abc-iut-vs-openai.js — 4K infographic "abc: IUT vs. OpenAI".
 *
 *   make -C abc && node scripts/infographic/abc-iut-vs-openai.js
 *       → docs/abc-iut-vs-openai-infographic.svg (master)
 *         docs/abc-iut-vs-openai-infographic.png (3840×2160)
 *   --svg-only   skip the PNG
 *
 * Every number on the page comes from abc/abcdemo, the C demo beside this script:
 *   · abcdemo search 1000000 --q 1 --json   every abc hit with c ≤ 10^6 (the scatter, the census)
 *   · abcdemo triple 2 6436341              the arithmetic saving for the best known triple
 *   · abcdemo frey 2 6436341                its Frey curve: the q-parameters IUT works with
 *   · abcdemo family 5                      1 + (3^m − 1) = 3^m, why exponent 1 fails
 * The two pipelines summarise "The abc conjecture" (OpenAI, 11 Dec 2026, §1.6 and §2–17)
 * and [IUTchI–IV] (Mochizuki, PRIMS 57, 2021); section numbers are given on each box.
 *
 * Layout (3840 × 2160):
 *   header      title, the statement, numbers
 *   row A       IUT pipeline · the shared target and the landscape of abc hits · OpenAI pipeline
 *   row B       one triple through both lenses · exponent one and exceptional ranges · at a glance
 */
'use strict';
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const BIN = path.join(ROOT, 'abc', 'abcdemo');
const OUT_SVG = path.join(ROOT, 'docs', 'abc-iut-vs-openai-infographic.svg');
const OUT_PNG = path.join(ROOT, 'docs', 'abc-iut-vs-openai-infographic.png');
const W = 3840, H = 2160;

const fail = msg => { console.error(msg); process.exit(1); };
if (!fs.existsSync(BIN)) fail('abc/abcdemo is not built: run `make -C abc` first');
const run = args => execFileSync(BIN, args, { encoding: 'utf8', maxBuffer: 1 << 26 });
const num = (s, re, what) => { const m = s.match(re); if (!m) fail('could not read ' + what); return parseFloat(m[1]); };

/* ------------------------------------------------------------ data */
console.log('searching c ≤ 10^6 …');
const search = JSON.parse(run(['search', '1000000', '--q', '1', '--top', '100000', '--json']));
if (search.count !== search.hits_q_gt_1) fail(`search lists ${search.count} of ${search.hits_q_gt_1} hits`);
const hits = search.triples;

const tri = run(['triple', '2', '6436341']);
const saving = {
  H: num(tri, /H = log c\s+= ([\d.]+)/, 'H'), R: num(tri, /R = log rad\(abc\) = ([\d.]+)/, 'R'),
  q: num(tri, /quality q = H\/R\s+= ([\d.]+)/, 'q'), rad: num(tri, /rad\(abc\) = (\d+)/, 'rad'),
  inf: num(tri, /\(H \+ log a\)\/2\s+=\s+([\d.]+)/, 'inf'), fin: num(tri, /- R\)\/2 =\s+([\d.]+)/, 'fin'),
  net: num(tri, /net  = inf - fin  = (-?[\d.]+)/, 'net'), eta: num(tri, /eta <= 1 - R\/H = ([\d.]+)/, 'eta'),
};
const frey = run(['frey', '2', '6436341']);
const freyRows = [...frey.matchAll(/^\s+(\d+)\s+(\d+)\s+(\d+|-)\s+(.+)$/gm)].map(m => ({ p: m[1], e: m[2], q: m[3], what: m[4] })).sort((x, y) => x.p - y.p);
const freyLog = { q: num(frey, /log q \(sum of ord_p\(q\) log p\) = ([\d.]+)/, 'log q'), N: num(frey, /log N_odd \(each p once\) = ([\d.]+)/, 'log N'), D: num(frey, /log\|Delta\| = ([\d.]+)/, 'log Delta') };
const fam = run(['family', '5']);
const famRows = [...fam.matchAll(/^\s+(\d)\s+(\d+)\s+(\d+)\s+(\d+)\s+([\d.]+)\s+([\d.]+)\s+q = ([\d.]+)/gm)].map(m => ({ j: +m[1], m: +m[2], v2: +m[3], c: m[4], ratio: +m[5], bound: +m[6], q: +m[7] }));
if (famRows.length !== 5) fail('could not parse abcdemo family');

/* census of exceptional triples at η = 1/4 (q ≥ 4/3), by range I_j = [2^(2^j), 2^(2^(j+1))) */
const ETA = 0.25, QE = 1 / (1 - ETA);
const census = [];
for (let j = 0; j <= 4; j++) {
  const lo = 2 ** (2 ** j), hi = 2 ** (2 ** (j + 1));
  const inr = hits.filter(t => t.c >= lo && t.c < hi);
  const ex = inr.filter(t => t.q >= QE);
  census.push({ j, lo: 2 ** j, hi: 2 ** (j + 1), hits: inr.length, ex: ex.length, cut: hi - 1 > 1e6 });
}

const data = {
  hits: hits.map(t => [t.a, t.b, t.c, t.rad, t.q]), nHits: hits.length, N: search.N,
  best: hits.slice().sort((x, y) => y.q - x.q).slice(0, 4),
  saving, freyRows, freyLog, famRows, census, ETA, QE,
  generated: new Date().toISOString().slice(0, 10),
};

/* ------------------------------------------------------------ layout (runs in Chromium) */
function layout(D) {
  const W = 3840, H = 2160, M = 80;
  const C = {
    surface: '#fcfcfb', panel: '#f4f4f1', line: '#e4e3df', text: '#0b0b0b', text2: '#52514e', muted: '#8a8984',
    iut: '#2a78d6', oai: '#eb6834', shared: '#1baf7a', red: '#d03b3b', violet: '#6250d6',
  };
  const SANS = "Inter, 'Inter Display', 'DejaVu Sans', Arial, sans-serif";
  const MONO = "'JetBrains Mono', 'DejaVu Sans Mono', 'Liberation Mono', monospace";
  const SYM = "'DejaVu Sans', Inter, sans-serif";

  const cv = document.createElement('canvas').getContext('2d');
  const measure = (s, font, size, weight) => { cv.font = `${weight || 400} ${size}px ${font}`; return cv.measureText(s).width; };
  const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
  const out = [];
  const text = (x, y, s, o = {}) => {
    const font = o.font || SANS, size = o.size || 20, weight = o.weight || 400, fill = o.fill || C.text, anchor = o.anchor || 'start';
    out.push(`<text x="${x.toFixed(1)}" y="${y.toFixed(1)}" font-family="${font}" font-size="${size}" font-weight="${weight}" fill="${fill}" text-anchor="${anchor}"${o.italic ? ' font-style="italic"' : ''}${o.extra || ''}>${esc(s)}</text>`);
    return measure(s, font, size, weight);
  };
  const rect = (x, y, w, h, o = {}) => out.push(`<rect x="${x.toFixed(1)}" y="${y.toFixed(1)}" width="${Math.max(0, w).toFixed(1)}" height="${Math.max(0, h).toFixed(1)}" rx="${o.rx ?? 0}" fill="${o.fill || 'none'}"${o.stroke ? ` stroke="${o.stroke}" stroke-width="${o.sw || 1}"` : ''}${o.dash ? ` stroke-dasharray="${o.dash}"` : ''}${o.opacity != null ? ` opacity="${o.opacity}"` : ''}/>`);
  const line = (x1, y1, x2, y2, o = {}) => out.push(`<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="${o.stroke || C.line}" stroke-width="${o.sw || 1}"${o.dash ? ` stroke-dasharray="${o.dash}"` : ''}${o.marker ? ` marker-end="url(#${o.marker})"` : ''}${o.cap ? ` stroke-linecap="${o.cap}"` : ''}/>`);
  const circle = (x, y, r, o = {}) => out.push(`<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="${r}" fill="${o.fill || 'none'}"${o.stroke ? ` stroke="${o.stroke}" stroke-width="${o.sw || 1}"` : ''}${o.opacity != null ? ` opacity="${o.opacity}"` : ''}/>`);
  const tint = (hex, a) => { const n = parseInt(hex.slice(1), 16), r = n >> 16, g = (n >> 8) & 255, b = n & 255; const bg = [252, 252, 251]; const mix = (c, s) => Math.round(s + (c - s) * a); return `rgb(${mix(r, bg[0])},${mix(g, bg[1])},${mix(b, bg[2])})`; };
  const wrap = (x, y, s, width, o = {}) => {
    const size = o.size || 20, lh = o.lh || size * 1.35; const words = s.split(' '); let cur = '', yy = y;
    for (const w of words) {
      const t = cur ? cur + ' ' + w : w;
      if (measure(t, o.font || SANS, size, o.weight) > width && cur) { text(x, yy, cur, o); yy += lh; cur = w; } else cur = t;
    }
    if (cur) { text(x, yy, cur, o); yy += lh; }
    return yy;
  };
  const wrapH = (s, width, o = {}) => {   /* height a wrap would take */
    const size = o.size || 20, lh = o.lh || size * 1.35; const words = s.split(' '); let cur = '', n = 0;
    for (const w of words) { const t = cur ? cur + ' ' + w : w; if (measure(t, o.font || SANS, size, o.weight) > width && cur) { n++; cur = w; } else cur = t; }
    return (n + (cur ? 1 : 0)) * lh;
  };
  const panel = (x, y, w, h, title, col) => {
    rect(x, y, w, h, { rx: 16, fill: C.panel });
    if (col) rect(x, y, w, 8, { rx: 4, fill: col });
    text(x + 32, y + 56, title, { size: 34, weight: 700 });
  };
  const pill = (x, y, s, col, o = {}) => {
    const size = o.size || 15, w = measure(s, SANS, size, 700) + 20;
    rect(x, y - size - 3, w, size + 11, { rx: (size + 11) / 2, fill: o.solid ? col : tint(col, 0.16) });
    text(x + 10, y + 1, s, { size, weight: 700, fill: o.solid ? '#fff' : col });
    return w;
  };
  const stage = (x, y, w, label) => { text(x, y, label, { size: 16, weight: 700, fill: C.muted, extra: ' letter-spacing="1.6"' }); line(x, y + 10, x + w, y + 10, { stroke: C.line, sw: 1.5 }); };

  out.push(`<defs>${[['arrI', C.iut], ['arrO', C.oai], ['arrM', C.muted], ['arrS', C.shared]].map(([id, c]) => `<marker id="${id}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="${c}"/></marker>`).join('')}</defs>`);
  rect(0, 0, W, H, { fill: C.surface });

  /* ================================================================ header */
  text(M, 104, 'abc: IUT vs. OpenAI', { size: 80, weight: 800 });
  const tw = measure('abc: IUT vs. OpenAI', SANS, 80, 800);
  text(M + tw + 36, 104, 'two claimed roads to the same inequality', { size: 40, weight: 500, fill: C.text2 });
  wrap(M, 158,
    'Coprime positive integers a + b = c. The abc conjecture (Masser, Oesterlé, 1985): for every ε > 0 there is K_ε with c ≤ K_ε · rad(abc)^(1+ε), where rad(abc) is the product of the distinct primes dividing abc. ' +
    'Shinichi Mochizuki\'s inter-universal Teichmüller theory (posted 2012, published 2021) reaches it through the Frey elliptic curve and a non-ring "Θ-link" between copies of arithmetic; its key step, Cor. 3.12, is disputed. ' +
    'OpenAI\'s manuscript of 11 December 2026 (82 pp., written by an unnamed internal model, not yet reviewed) works with a + b = c directly: integer matrices, Witt-vector jets mod p and a tensor functional, with an explicit threshold.',
    2480, { size: 23, fill: C.text2, lh: 32 });
  const stats = [
    ['1.6299', 'best known quality', '2 + 3¹⁰·109 = 23⁵'], [String(D.nHits), 'abc hits c ≤ 10⁶', 'computed by abcdemo'],
    ['~720 pp.', 'IUT I–IV', 'PRIMS 57 (2021)'], ['82 pp.', 'OpenAI paper', '+ companion preprints'], ['tow₆(10¹⁵N)', 'OpenAI threshold', 'Theorem A'],
  ];
  let sx = W - M - stats.length * 196 + 16;
  for (const [v, l, s] of stats) {
    rect(sx, 40, 180, 160, { rx: 14, fill: C.panel });
    const vs = measure(v, SANS, 44, 700) > 160 ? 32 : 44;
    text(sx + 90, 106, v, { size: vs, weight: 700, anchor: 'middle' });
    text(sx + 90, 146, l, { size: 17, fill: C.text2, anchor: 'middle', weight: 600 });
    text(sx + 90, 174, s, { size: 14, fill: C.muted, anchor: 'middle' });
    sx += 196;
  }

  /* ================================================================ row A */
  const AY = 300, AH = 1150;
  const COLW = 1240, MIDX = M + COLW + 40, MIDW = W - 2 * M - 2 * COLW - 80, RX = MIDX + MIDW + 40;

  /* --- a pipeline column */
  const pipeline = (x, title, sub, col, steps, statusPills, statusText) => {
    panel(x, AY, COLW, AH, title, col);
    wrap(x + 32, AY + 92, sub, COLW - 64, { size: 19, fill: C.text2, lh: 25 });
    let y = AY + 150;
    const bx = x + 32, bw = COLW - 64, gap = 13;
    const foot = 116;
    const avail = AY + AH - foot - y - gap * (steps.length - 1);
    const hs = steps.map(s => 54 + wrapH(s.body, bw - 120, { size: 17, lh: 22 }) + 10);
    const extra = Math.max(0, (avail - hs.reduce((a, b) => a + b, 0)) / steps.length);
    if (avail < hs.reduce((a, b) => a + b, 0)) console.warn(title + ' overflow by ' + (hs.reduce((a, b) => a + b, 0) - avail));
    steps.forEach((s, i) => {
      const h = hs[i] + extra, bad = !!s.flag;
      rect(bx, y, bw, h, { rx: 12, fill: '#fff', stroke: bad ? C.red : tint(col, 0.45), sw: bad ? 3 : 1.5 });
      rect(bx, y, 8, h, { rx: 4, fill: bad ? C.red : col });
      circle(bx + 50, y + 40, 22, { fill: bad ? C.red : col });
      text(bx + 50, y + 48, String(i + 1), { size: 22, weight: 700, fill: '#fff', anchor: 'middle' });
      text(bx + 90, y + 44, s.title, { size: 25, weight: 700 });
      const ttw = measure(s.title, SANS, 25, 700);
      if (s.flag) pill(bx + 90 + ttw + 16, y + 42, s.flag, C.red, { solid: true, size: 15 });
      if (s.pre) pill(bx + 90 + ttw + 16, y + 42, 'RESTS ON A COMPANION PREPRINT', C.violet, { size: 15 });
      text(bx + bw - 18, y + 40, s.ref, { size: 15, fill: C.muted, anchor: 'end' });
      wrap(bx + 90, y + 76, s.body, bw - 120, { size: 17, fill: C.text2, lh: 22 });
      if (i < steps.length - 1) line(bx + 50, y + h + 2, bx + 50, y + h + gap - 2, { stroke: col, sw: 3, marker: col === C.iut ? 'arrI' : 'arrO' });
      y += h + gap;
    });
    /* status footer */
    let px = bx;
    const fy = AY + AH - 68;
    text(px, fy - 4, 'STATUS', { size: 15, weight: 700, fill: C.muted, extra: ' letter-spacing="1.6"' });
    px += 90;
    for (const [s, c, solid] of statusPills) px += pill(px, fy - 3, s, c, { solid, size: 16 }) + 10;
    wrap(bx, fy + 30, statusText, bw, { size: 16, fill: C.text2, lh: 21 });
  };

  pipeline(M, 'IUT: through the Frey curve and the Θ-link',
    'Mochizuki, Inter-universal Teichmüller theory I–IV. abc becomes a bound on the q-parameters of an elliptic curve, proved by comparing many copies of the arithmetic that share only part of their structure.',
    C.iut, [
      { title: 'Frey curve', ref: 'IUT IV §1–2 · Frey 1986', body: 'y² = x(x − a)(x + b), Δ = 16(abc)². At each odd p | abc two roots meet mod p: multiplicative reduction, a Tate curve with ord_p(q) = 2·ord_p(abc). "Each prime once" is the conductor; abc becomes a Szpiro-type bound log q ≲ 6(1+ε)·log-conductor.' },
      { title: 'Initial Θ-data', ref: '[IUTchI] Def. 3.1', body: 'The curve over a number field F, a prime l ≥ 5, the places V and the bad places V^bad_mod with their q-parameters q̲_v, and a cusp ε̲. Everything that follows is built from this tuple.' },
      { title: 'Θ±ell NF-Hodge theaters', ref: '[IUTchI] §4–6', body: 'A Hodge theater is one full copy of the arithmetic: prime-strips (Galois groups and monoids) at every v, glued along an additive ±-symmetry (F_l^±) and a multiplicative symmetry (F_l^*).' },
      { title: 'Θ-link and log-link: the log-theta lattice', ref: '[IUTchII]–[IUTchIII] §1', body: 'The Θ-link sends the Θ-pilot q̲^(j²), j = 1 … l*, of one theater to q̲ in the next, but only through units and value groups (mono-analytic data), never the ring structure. log-links run vertically: the p-adic logarithm inside one column.' },
      { title: 'Multiradial algorithm', ref: '[IUTchIII] Thm. 3.11', body: 'Rebuild the Θ-pilot as seen from the far side of the link from étale-like ("coric") data that all theaters share: Kummer theory, log-shells, the Gaussian monoids. The cost is three indeterminacies, (Ind1), (Ind2), (Ind3).' },
      { title: 'Corollary 3.12', flag: 'DISPUTED', ref: '[IUTchIII] Cor. 3.12', body: 'Compare log-volumes: −|log(Θ)| ≤ −|log(q)|. Scholze and Stix (2018) argue that once the identifications are made consistent the inequality says nothing; Mochizuki replies that they changed the theory. The dispute is unresolved.' },
      { title: 'Diophantine inequalities', ref: '[IUTchIV] Thm. 1.10, Cor. 2.3', body: 'For elliptic curves in general position: log q ≤ (6 + ε)(log-different + log-conductor) + const. Szpiro, then abc over number fields. The 2012 text gives no constants. Numerical ones (Mochizuki et al., Kodai Math. J. 2022) rest on the same Cor. 3.12.' },
    ],
    [['published', C.iut, false], ['Cor. 3.12 disputed', C.red, true]],
    'Posted 2012; published in PRIMS 57 (2021), a journal Mochizuki edits. Most number theorists outside Kyoto do not accept the proof. No formal verification exists.');

  pipeline(RX, 'OpenAI: integer matrices, Witt jets, tensors',
    '"The abc conjecture", OpenAI, dated 11 Dec 2026. A proof by contradiction: a long list of triples with too small a radical would give integer matrices that the product formula and a tensor functional cannot both allow.',
    C.oai, [
      { title: 'Assume a long exceptional list', ref: '§1.6, §4.1, Prop. 4.1', body: 'If abc failed for ε, then with η = ε/(1+ε) there would be triples with R = log rad(abc) ≤ (1 − η)·H, H = log c, at heights H₁ ≥ H_min and H_(i+1) ≥ Λ·H_i, for any length. Prop. 4.1: no list of length M exists.' },
      { title: 'Digits as coordinates', ref: '§4.2, (4.3)', body: 'Split each entry as x = Π G_(x,e)^e, e ≤ E, dividing every prime exponent by E. Write the G\'s in base ⌈e^(H/k)⌉: each triple becomes a point z_i of small integers, and three polynomials a(t), b(t), c(t) give back a, b, c.' },
      { title: 'Probes and the arithmetic saving', ref: '§1.6, §4.3', body: 'Three integer matrices per triple, built from Taylor coefficients. The probe for a costs (H + log a)/2 at ∞; the divisible probes save (log a + log b + log c − R)/2 at the primes. log a cancels: Σ_v min_ℓ log‖S_(i,ℓ)‖_v ≤ −ηTH_i/4.' },
      { title: 'Witt jets mod p', ref: '§2–4, Thm. 2.1', body: 'Over F_p, one polynomial matrix G must make G·S_(i,1) ≡ G·S_(i,2) ≡ G·S_(i,3) to high order at every z_i and give the identity at a target. Digits become Witt vectors with formal increments (slot j: weight p^j, energy j·p^j); vanishing in the directions X, Y, X + Y at once.' },
      { title: 'From identities to linear maps', ref: '§5–8', body: 'Polarization through a Koszul complex; packets of jets in an upper unitriangular group over Witt vectors; a robust decoder; rational Hermite transport matrices, fixed before the prime p is chosen.' },
      { title: 'Arithmetic tensor geometry', flag: 'COMPANION PREPRINT', ref: '§9–12, [34] Thm. A.1', body: 'A functional on tensors whose legs sit at points of a plane (Strassen\'s asymptotic spectrum plus mean width), with an adelic comparison theorem. Put the target probe in m positions: char 0 gives ≤ m·P(U) + O(1); the decoder mod p gains a multiple of log m. Contradiction.' },
      { title: 'What comes out', ref: '§13–17, [35]', body: 'Thm D: at most exp(exp(exp(10¹²/η))) exceptional ranges. Thm A: c ≤ max{tow₆(10¹⁵N), rad(abc)^(1+ε)}, with N = 1 + ⌈1/ε⌉, via an effective Vojta inequality [35]. Thms B, C: moving binary forms and marked curves, so abc holds over every number field.' },
    ].map(s => s.flag === 'COMPANION PREPRINT' ? Object.assign(s, { flag: undefined, pre: true }) : s),
    [['unreviewed', C.oai, true], ['Lean statements (per OpenAI)', C.violet, false]],
    'Posted 12 Dec 2026 as "raw research data". OpenAI says Lean statement files cover the headline results; no outside check of the abc files or review of the mathematics has been published yet (13 Dec 2026). It relies on companion preprints [34]–[36].');

  /* --- middle: the shared target + the landscape */
  panel(MIDX, AY, MIDW, AH, 'The shared target', C.shared);
  let my = AY + 110;
  const mx = MIDX + 32, mw = MIDW - 64;
  rect(mx, my - 6, mw, 128, { rx: 12, fill: '#fff', stroke: tint(C.shared, 0.5), sw: 1.5 });
  out.push(`<text x="${(MIDX + MIDW / 2).toFixed(1)}" y="${(my + 56).toFixed(1)}" font-family="${SYM}" font-size="50" font-weight="700" fill="${C.text}" text-anchor="middle">c ≤ K<tspan font-size="30" dy="10">ε</tspan><tspan dy="-10"> · rad(abc)</tspan><tspan font-size="30" dy="-22">1+ε</tspan></text>`);
  text(MIDX + MIDW / 2, my + 96, 'for all coprime a + b = c, for every ε > 0', { size: 20, fill: C.text2, anchor: 'middle' });
  my += 160;
  my = wrap(mx, my, 'quality q = log c / log rad(abc). Most triples have q < 1. abc says q > 1 + ε happens only finitely often. Exponent 1 alone fails (see below), so 1 + ε is best possible.', mw, { size: 19, fill: C.text2, lh: 25 });
  my += 10;
  const b0 = D.best[0];
  text(mx, my + 8, 'BEST KNOWN', { size: 15, weight: 700, fill: C.muted, extra: ' letter-spacing="1.6"' });
  text(mx + 130, my + 8, '2 + 3¹⁰·109 = 23⁵', { font: SYM, size: 22, weight: 700 });
  text(mx + mw, my + 8, `rad = ${D.saving.rad} · q = ${D.saving.q.toFixed(4)}`, { size: 19, fill: C.text2, anchor: 'end' });
  my += 46;

  /* scatter: log10 rad(abc) vs log10 c for every hit with c ≤ 10^6 */
  stage(mx, my, mw, `EVERY ABC HIT WITH c ≤ 10⁶ (${D.nHits} TRIPLES, c > rad(abc))`);
  my += 34;
  const px0 = mx + 70, py0 = AY + AH - 80, pw = mw - 90, ph = py0 - my - 10;
  const XMAX = 6, YMAX = 7.2;
  const X = v => px0 + (v / XMAX) * pw, Y = v => py0 - (v / YMAX) * ph;
  for (let v = 0; v <= XMAX; v++) { line(X(v), py0, X(v), Y(YMAX), { stroke: C.line }); text(X(v), py0 + 26, '10' + '⁰¹²³⁴⁵⁶'[v], { size: 17, fill: C.muted, anchor: 'middle' }); }
  for (let v = 0; v <= 7; v++) { line(px0, Y(v), X(XMAX), Y(v), { stroke: C.line }); text(px0 - 12, Y(v) + 6, '10' + '⁰¹²³⁴⁵⁶⁷'[v], { size: 17, fill: C.muted, anchor: 'end' }); }
  text(X(XMAX), py0 + 54, 'rad(abc) →', { size: 17, fill: C.text2, anchor: 'end' });
  text(px0 - 60, Y(YMAX) - 14, '↑ c', { size: 17, fill: C.text2 });
  /* quality lines c = rad^q */
  for (const [q, lab] of [[1, 'q = 1'], [1.2, '1.2'], [1.4, '1.4'], [1.6, '1.6']]) {
    const xe = Math.min(XMAX, YMAX / q);
    line(X(0), Y(0), X(xe), Y(xe * q), { stroke: q === 1 ? C.text2 : C.muted, sw: q === 1 ? 2 : 1.5, dash: q === 1 ? undefined : '6 6' });
    text(X(xe) + (xe < XMAX ? -4 : 6), Y(xe * q) + (xe < XMAX ? -10 : 5), lab, { size: 16, fill: C.text2, anchor: xe < XMAX ? 'middle' : 'start', weight: 600 });
  }
  for (const [a, b, c, r, q] of D.hits) circle(X(Math.log10(r)), Y(Math.log10(c)), 4, { fill: q >= D.QE ? C.oai : C.iut, opacity: q >= D.QE ? 0.95 : 0.55 });
  /* the best known triple, beyond 10^6 */
  const rx_ = X(Math.log10(D.saving.rad)), ry_ = Y(Math.log10(6436343));
  circle(rx_, ry_, 9, { fill: C.shared, stroke: '#fff', sw: 2 });
  text(rx_ - 16, ry_ + 6, '2 + 3¹⁰·109 = 23⁵, q = 1.630 (beyond 10⁶)', { size: 17, weight: 700, anchor: 'end', extra: ' paint-order="stroke" stroke="#f4f4f1" stroke-width="6"' });
  for (const t of D.best.slice(0, 3)) {
    const x = X(Math.log10(t.rad)), y = Y(Math.log10(t.c));
    circle(x, y, 7, { fill: C.oai, stroke: '#fff', sw: 2 });
    text(x - 14, y + 5, `${t.a} + ${t.b} = ${t.c}   q = ${t.q.toFixed(3)}`, { size: 16, fill: C.text, weight: 600, anchor: 'end', extra: ' paint-order="stroke" stroke="#f4f4f1" stroke-width="6"' });
  }
  /* legend */
  const lgy = Y(2.2), lgx = X(3.3);
  rect(lgx, lgy - 6, X(XMAX) - lgx - 4, 100, { rx: 8, fill: '#fff', stroke: C.line });
  circle(lgx + 20, lgy + 14, 6, { fill: C.oai }); text(lgx + 34, lgy + 20, `q ≥ 4/3: exceptional at η = 1/4`, { size: 16, fill: C.text });
  circle(lgx + 20, lgy + 42, 6, { fill: C.iut, opacity: 0.6 }); text(lgx + 34, lgy + 48, '1 < q < 4/3', { size: 16, fill: C.text });
  circle(lgx + 20, lgy + 70, 7, { fill: C.shared }); text(lgx + 34, lgy + 76, 'best known triple (c > 10⁶)', { size: 16, fill: C.text });
  text(X(3.0), Y(0.9), 'below q = 1: c < rad(abc), the usual case', { size: 16, fill: C.muted, italic: true });

  /* ================================================================ row B */
  const BY = AY + AH + 30, BH = H - 60 - BY;
  const B1W = 1240, B2W = 1080, B1X = M, B2X = B1X + B1W + 40, B3X = B2X + B2W + 40, B3W = W - M - B3X;

  /* --- B1: one triple, two lenses */
  panel(B1X, BY, B1W, BH, 'One triple, two lenses:  2 + 3¹⁰·109 = 23⁵', C.shared);
  const S = D.saving;
  let y1 = BY + 100;
  const lx = B1X + 32, lw = (B1W - 64 - 40) / 2, rx2 = lx + lw + 40;
  stage(lx, y1, lw, 'OPENAI LENS · THE ARITHMETIC SAVING');
  stage(rx2, y1, lw, 'IUT LENS · THE FREY CURVE\'S q-PARAMETERS');
  y1 += 40;
  /* bars: cost at ∞, saving at primes, net */
  const bmax = Math.max(S.inf, S.fin) * 1.08, bw0 = lw - 290;
  const bar = (y, label, v, col, sub) => {
    text(lx, y + 24, label, { size: 20, weight: 600 });
    text(lx, y + 48, sub, { size: 15, fill: C.muted });
    const w = Math.abs(v) / bmax * bw0;
    rect(lx + 210, y + 4, w, 36, { rx: 4, fill: col });
    text(lx + 210 + w + 10, y + 31, (v >= 0 ? '' : '−') + Math.abs(v).toFixed(2), { size: 22, weight: 700 });
  };
  bar(y1, 'cost at ∞', S.inf, C.oai, '(H + log a)/2');
  bar(y1 + 84, 'saving at primes', S.fin, C.shared, '(log a+log b+log c − R)/2');
  line(lx, y1 + 160, lx + lw, y1 + 160, { stroke: C.line });
  bar(y1 + 176, 'net', S.net, C.red, 'cost − saving = (R − H)/2');
  wrap(lx, y1 + 272, `Per unit of T, in natural logs: H = ${S.H.toFixed(3)}, R = ${S.R.toFixed(3)}. The log a terms cancel even when a = 1. A negative net can't come from a single common row (product formula), so the three probes must differ. Theorem 2.1 shows a long list of such triples can't also share one polynomial certificate.`, lw, { size: 18, fill: C.text2, lh: 24 });
  /* frey table */
  let fy2 = y1 + 4;
  text(rx2, fy2 + 18, 'y² = x(x − 2)(x + 6436341),  Δ = 16(abc)²', { font: SYM, size: 18, weight: 600 });
  fy2 += 50;
  const cols = [0, 110, 210, 330];
  ['p | abc', 'ord_p(abc)', 'ord_p(q)', 'reduction'].forEach((h, i) => text(rx2 + cols[i], fy2, h, { size: 15, weight: 700, fill: C.muted }));
  fy2 += 10;
  for (const r of D.freyRows) {
    fy2 += 36;
    text(rx2 + cols[0], fy2, r.p, { font: MONO, size: 19 });
    text(rx2 + cols[1], fy2, r.e, { font: MONO, size: 18 });
    text(rx2 + cols[2], fy2, r.q, { font: MONO, size: 18, weight: 700, fill: r.q === '-' ? C.muted : C.iut });
    text(rx2 + cols[3], fy2, r.p === '2' ? 'at 2: depends on a, b mod 16' : 'multiplicative (Tate curve)', { size: 16, fill: C.text2 });
  }
  fy2 += 40;
  text(rx2, fy2, `log q (odd part) = ${D.freyLog.q.toFixed(2)}     log N_odd = ${D.freyLog.N.toFixed(2)}`, { size: 20, weight: 600 });
  fy2 += 30;
  text(rx2, fy2, `ratio ${(D.freyLog.q / D.freyLog.N).toFixed(2)}, against Szpiro's 6 + ε (up to a constant)`, { size: 18, fill: C.text2 });
  fy2 += 40;
  wrap(rx2, fy2, 'IUT bounds log q, the sum of ord_p(q)·log p over the bad places. Since ord_p(q) = 2·ord_p(abc), the bound turns back into abc. The OpenAI paper never builds this curve: it works on the line with 0, 1, ∞ marked.', lw, { size: 18, fill: C.text2, lh: 24 });

  /* --- B2: exponent one, and exceptional ranges */
  panel(B2X, BY, B2W, BH, 'Why 1 + ε, and how rarely abc nearly fails', C.shared);
  let y2 = BY + 100;
  const x2 = B2X + 32, w2 = B2W - 64;
  stage(x2, y2, w2, '1 + (3^m − 1) = 3^m,  m = 2^j:  2^(j+2) DIVIDES 3^m − 1');
  y2 += 38;
  const fc = [0, 60, 130, 420, 600];
  ['j', 'm', 'c = 3^m', 'c / rad(abc)', '≥ 2^(j+1)/3'].forEach((h, i) => text(x2 + fc[i], y2, h, { size: 15, weight: 700, fill: C.muted }));
  for (const r of D.famRows) {
    y2 += 27;
    text(x2 + fc[0], y2, String(r.j), { font: MONO, size: 17 });
    text(x2 + fc[1], y2, String(r.m), { font: MONO, size: 17 });
    text(x2 + fc[2], y2, r.c, { font: MONO, size: 17 });
    text(x2 + fc[3], y2, r.ratio.toFixed(2), { font: MONO, size: 17, weight: 700 });
    text(x2 + fc[4], y2, r.bound.toFixed(2), { font: MONO, size: 17, fill: C.text2 });
  }
  y2 += 26;
  text(x2, y2, 'c/rad(abc) grows without bound, so no fixed K works with exponent exactly 1.', { size: 16, fill: C.text2 });
  y2 += 44;
  stage(x2, y2, w2, `EXCEPTIONAL RANGES (THEOREM D) · η = 1/4, c ≤ 10⁶`);
  y2 += 30;
  const cb = D.census.filter(r => r.j >= 1);
  const cmax = Math.max(...cb.map(r => r.hits));
  const cbw = w2 - 440;
  for (const r of cb) {
    text(x2, y2 + 21, `I_${r.j} = [2^${r.lo}, 2^${r.hi})${r.cut ? '*' : ''}`, { font: SYM, size: 17 });
    const wh = r.hits / cmax * cbw, we = r.ex / cmax * cbw;
    rect(x2 + 190, y2 + 4, Math.max(wh, 1), 24, { rx: 4, fill: tint(C.iut, 0.45) });
    if (r.ex) rect(x2 + 190, y2 + 4, Math.max(we, 3), 24, { rx: 4, fill: C.oai });
    text(x2 + 190 + Math.max(wh, 1) + 10, y2 + 23, `${r.hits} hit${r.hits === 1 ? "" : "s"} · ${r.ex} exceptional`, { size: 16, fill: C.text });
    y2 += 38;
  }
  y2 += 24;
  wrap(x2, y2, `Exceptional means log rad(abc) ≤ (1 − η)·log c, here q ≥ 4/3 (orange; pale = every hit). * cut at 10⁶. Theorem D: at most exp(exp(exp(10¹²/η))) ranges I_j contain an exceptional triple. It says how many, not where the last one is; Theorem A's tower bound covers that.`, w2, { size: 16, fill: C.text2, lh: 21 });

  /* --- B3: at a glance */
  panel(B3X, BY, B3W, BH, 'At a glance', C.shared);
  const rows = [
    ['Author', 'Shinichi Mochizuki (RIMS, Kyoto)', 'an unnamed internal OpenAI model'],
    ['Dates', 'posted 2012 · PRIMS 2021', 'dated 11 Dec 2026 · posted 12 Dec 2026'],
    ['Starts from', 'the Frey curve of a + b = c', 'a + b = c as (a : b) on P¹ with 0, 1, ∞ marked'],
    ['"Each prime once"', 'conductor: multiplicative reduction', 'truncated count N⁽¹⁾: the radical itself'],
    ['Engine', 'copies of arithmetic, Θ-link, anabelian reconstruction', 'probes, Witt jets mod p, tensor functional'],
    ['Inequality from', 'log-volumes of the Θ-pilot (Cor. 3.12)', 'product formula vs. a gain of c·log m'],
    ['Explicit constant', 'not in 2012 text; numerical 2022', 'yes: tow₆(10¹⁵N); least K_ε computable'],
    ['Also claims', 'Szpiro; Vojta for curves; number fields', 'Vojta-type heights on marked curves; number fields'],
    ['Formal check', 'none', 'Lean statement files (per OpenAI); outside check pending'],
    ['Status', 'disputed (Scholze–Stix 2018)', 'unreviewed (13 Dec 2026)'],
  ];
  let y3 = BY + 100;
  const x3 = B3X + 32, w3 = B3W - 64, c1 = 190, cw = (w3 - c1 - 20) / 2;
  text(x3 + c1, y3, 'IUT', { size: 20, weight: 700, fill: C.iut });
  text(x3 + c1 + cw + 20, y3, 'OpenAI', { size: 20, weight: 700, fill: C.oai });
  y3 += 14;
  const rowH = (BH - 150) / rows.length;
  for (const [k, a, b] of rows) {
    line(x3, y3, x3 + w3, y3, { stroke: C.line });
    text(x3, y3 + 30, k, { size: 16, weight: 700, fill: C.text2 });
    const red = k === 'Status';
    wrap(x3 + c1, y3 + 30, a, cw - 10, { size: 16, lh: 20, fill: red ? C.red : C.text, weight: red ? 700 : 400 });
    wrap(x3 + c1 + cw + 20, y3 + 30, b, cw - 10, { size: 16, lh: 20, fill: C.text, weight: red ? 700 : 400 });
    y3 += rowH;
  }

  /* footer */
  text(M, H - 22, `Numbers from abc/abcdemo (exact integer arithmetic): search 1000000, triple / frey 2 6436341, family 5. Sources: OpenAI, "The abc conjecture" (11 Dec 2026); Mochizuki, IUT I–IV, PRIMS 57 (2021); Scholze–Stix, "Why abc is still a conjecture" (2018).`, { size: 15, fill: C.muted });
  text(W - M, H - 22, `oneman/motizukipdf · scripts/infographic/abc-iut-vs-openai.js · ${D.generated}`, { size: 15, fill: C.muted, anchor: 'end' });

  return `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="${SANS}">
<title>abc: IUT vs. OpenAI</title>
${out.join('\n')}
</svg>`;
}

/* ------------------------------------------------------------ render */
(async () => {
  const svgOnly = process.argv.includes('--svg-only');
  const { chromium } = require('playwright');
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: W, height: H }, deviceScaleFactor: 1 });
  page.on('console', m => { if (m.type() === 'warning' || m.type() === 'error') console.error('[page] ' + m.text()); });
  await page.setContent(`<!doctype html><html><body style="margin:0;background:#fcfcfb">
    <div style="font-family:Inter">x</div><div style="font-family:Inter;font-weight:600">x</div><div style="font-family:Inter;font-weight:700">x</div><div style="font-family:Inter;font-weight:800">x</div>
    <div style="font-family:'DejaVu Sans Mono'">x</div><div style="font-family:'DejaVu Sans'">≤ε⁰¹²³⁴⁵⁶⁷₆Θ</div></body></html>`);
  await page.evaluate(() => document.fonts.ready);
  const svg = await page.evaluate(`(${layout.toString()})(${JSON.stringify(data)})`);
  fs.writeFileSync(OUT_SVG, svg);
  console.log(`wrote ${path.relative(ROOT, OUT_SVG)} (${(svg.length / 1024).toFixed(0)} KB)`);
  if (!svgOnly) {
    await page.setContent(`<!doctype html><html><body style="margin:0;background:#fcfcfb">${svg}</body></html>`);
    await page.evaluate(() => document.fonts.ready);
    await page.screenshot({ path: OUT_PNG, clip: { x: 0, y: 0, width: W, height: H }, type: 'png' });
    console.log(`wrote ${path.relative(ROOT, OUT_PNG)} (${(fs.statSync(OUT_PNG).size / 1024).toFixed(0)} KB)`);
  }
  await browser.close();
})().catch(e => { console.error(e); process.exit(1); });
