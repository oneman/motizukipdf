#!/usr/bin/env node
/*
 * build.js — render local_saving.mp4, the film on the local saving (2.1) of OpenAI's
 * "The abc conjecture" (11 Dec 2026) at real triples, and its subtitles local_saving.srt.
 *
 * movie.html draws each frame on a canvas (window.frame(t)); this script fills window.DATA from
 * the abcp output that ../report/build.js writes to ../report/data/, loads the report's fonts,
 * and pipes the frames (JPEG) to ffmpeg, which encodes H.264 at 1920×1080. No audio; the captions
 * are burned in and also written as an .srt file.
 *
 * Usage:  node abcpaper/report/build.js        (runs abcp, writes report/data/*.json)
 *         node abcpaper/movie/build.js [--fps 30] [--out FILE.mp4] [--stills t1,t2,...]
 * --stills writes stills/still_<t>.jpg for the given times (seconds) instead of the film.
 * Needs: Playwright with Chromium, ffmpeg, and `npm ci` in abcpaper/report (the fonts).
 */
'use strict';
const fs = require('fs'), path = require('path'), { spawn } = require('child_process');

const HERE = __dirname, AP = path.resolve(HERE, '..'), REP = path.join(AP, 'report'), DATA = path.join(REP, 'data');
const arg = (k, d) => { const i = process.argv.indexOf(k); return i > 0 ? process.argv[i + 1] : d; };
const FPS = Number(arg('--fps', 30)), OUT = path.resolve(arg('--out', path.join(HERE, 'local_saving.mp4')));
const STILLS = arg('--stills', null);

function load(name) {
  const f = path.join(DATA, name);
  if (!fs.existsSync(f)) { console.error(`${path.relative(AP, f)} is missing: run \`node abcpaper/report/build.js\` first (it runs abcp and writes report/data/)`); process.exit(1); }
  return fs.readFileSync(f, 'utf8');
}
const DATA_JS = {
  top1: JSON.parse(load('top1.json')), nitaj: JSON.parse(load('nitaj.json')), paper: JSON.parse(load('paper-regime.json')),
  sweep: JSON.parse(load('sweep.json')), sweepAll: JSON.parse(load('sweep-all.json')),
  nchk: Number((load('selftest.txt').match(/bignum probes, (\d+) parameter sets/) || [])[1]),
};
if (!DATA_JS.nchk) { console.error('report/data/selftest.txt does not confirm the closed form'); process.exit(1); }

/* the report's fonts (Inter, Source Serif 4), with their url()s made absolute */
function fontCss() {
  const nm = path.join(REP, 'node_modules', '@fontsource');
  const files = [['inter', ['400', '600', '700']], ['source-serif-4', ['400', '600']]];
  let css = '';
  for (const [fam, ws] of files) for (const w of ws) {
    const f = path.join(nm, fam, `${w}.css`);
    if (!fs.existsSync(f)) { console.warn(`warning: ${path.relative(AP, f)} missing (npm ci in abcpaper/report); falling back to DejaVu`); return ''; }
    css += fs.readFileSync(f, 'utf8').replace(/url\(\.\/files\//g, `url(file://${path.join(nm, fam, 'files')}/`);
  }
  return css;
}

function srtTime(s) {
  const ms = Math.round(s * 1000), h = Math.floor(ms / 3600000), m = Math.floor(ms / 60000) % 60, sec = Math.floor(ms / 1000) % 60;
  return `${String(h).padStart(2, '0')}:${String(m).padStart(2, '0')}:${String(sec).padStart(2, '0')},${String(ms % 1000).padStart(3, '0')}`;
}

(async () => {
  const { chromium } = require('playwright');
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1920, height: 1080 } });
  page.on('pageerror', e => { console.error('page error:', e.message); process.exitCode = 1; });
  await page.addInitScript(`window.DATA = ${JSON.stringify(DATA_JS)};`);
  await page.goto('file://' + path.join(HERE, 'movie.html'));
  const css = fontCss();
  if (css) await page.addStyleTag({ content: css });
  await page.evaluate(async () => {
    const probe = 'Aη ζ ε ℓ Σ ≤ − · ⌈⌉ ⌊⌋ ‖ ∞ ⁰¹²³ ’“”';
    for (const f of ['400 20px Inter', '600 20px Inter', '700 20px Inter', '400 20px "Source Serif 4"', '600 20px "Source Serif 4"']) await document.fonts.load(f, probe);
    await document.fonts.ready;
  });
  if (!(await page.evaluate(() => window.ready === true))) { console.error('movie.html did not initialise'); process.exit(1); }
  const total = await page.evaluate(() => window.TOTAL), caps = await page.evaluate(() => window.captions());

  if (STILLS) {
    const dir = path.join(HERE, 'stills'); fs.mkdirSync(dir, { recursive: true });
    for (const t of STILLS.split(',').map(Number)) {
      const d = await page.evaluate(([t]) => window.frame(t, 0.95), [t]);
      fs.writeFileSync(path.join(dir, `still_${t}.jpg`), Buffer.from(d.split(',')[1], 'base64'));
    }
    console.log(`wrote ${STILLS.split(',').length} stills to ${path.relative(process.cwd(), dir)}/  (film: ${total} s)`);
    await browser.close(); return;
  }

  const srt = caps.map(([a, b, s], i) => `${i + 1}\n${srtTime(a)} --> ${srtTime(b)}\n${s}\n`).join('\n');
  fs.writeFileSync(OUT.replace(/\.mp4$/, '') + '.srt', srt);

  const n = Math.round(total * FPS); console.log(`${total} s, ${n} frames at ${FPS} fps -> ${path.relative(process.cwd(), OUT)}`);
  const ff = spawn('ffmpeg', ['-y', '-loglevel', 'error', '-f', 'image2pipe', '-framerate', String(FPS), '-c:v', 'mjpeg', '-i', '-',
    '-c:v', 'libx264', '-preset', 'medium', '-crf', '18', '-pix_fmt', 'yuv420p', '-movflags', '+faststart',
    '-metadata', 'title=The local saving (2.1) at real abc triples', OUT], { stdio: ['pipe', 'inherit', 'inherit'] });
  const done = new Promise((res, rej) => ff.on('close', c => c === 0 ? res() : rej(new Error('ffmpeg exited with ' + c))));
  const t0 = Date.now();
  for (let i = 0; i < n; i++) {
    const d = await page.evaluate(([t]) => window.frame(t, 0.93), [i / FPS]);
    if (!ff.stdin.write(Buffer.from(d.split(',')[1], 'base64'))) await new Promise(r => ff.stdin.once('drain', r));
    if (i % 900 === 0) console.log(`frame ${i} / ${n}  (${((Date.now() - t0) / 1000).toFixed(0)} s)`);
  }
  ff.stdin.end(); await done; await browser.close();
  console.log(`wrote ${path.relative(process.cwd(), OUT)} and its .srt in ${((Date.now() - t0) / 1000).toFixed(0)} s`);
})().catch(e => { console.error(e); process.exit(1); });
