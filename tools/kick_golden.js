/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The golden features of tests/kick_test.c: Kick Craft's own engine (makeKickEngine, the first <script> of the page, read only) plays
 * the FM-1 preset at the FM-1's rate, one hit from silence for each case, and this writes what the C must match: not the samples (the
 * C runs at 1x with tables and whole numbers, the page at 2x in floats) but what an ear hears of them: the level over 1.5 s, the level
 * in each 10 ms, the body's pitch at 20 and 200 ms, the power in three bands and the time to fall 60 dB.
 *   node tools/kick_golden.js [preset.kick.json] [page index.html] > tests/kick_golden.h
 * The same measures are in tests/kick_test.c: change both together. The page plays with its HPF switch OFF (valuesAt): the FM-1's kick has
 * no low cuts. */
'use strict';
const fs = require('node:fs');
const path = require('node:path');

const RATE = 24e6 / 544;                       /* the FM-1's rate: 24 MHz / 544 */
const SECONDS = 4, SLOT = 1.5, WINDOW = 0.01, FFT_SIZE = 65536;
const LENGTH = Math.floor(SECONDS * RATE), WINDOWS = Math.floor(LENGTH / Math.round(WINDOW * RATE));
const BANDS = [[0, 120], [120, 1000], [1000, 5000]];
/* the cases: each part's MOD LEVEL as the FM-1's knob 0 .. 127, in the FM-1's order (click, body, texture, rumble), and the tempo */
const CASES = [
  { name: 'all at 64', knob: [64, 64, 64, 64], tempo: 120 },
  { name: 'all at 127', knob: [127, 127, 127, 127], tempo: 120 },
  { name: 'as the owner plays it', knob: [127, 127, 64, 127], tempo: 120 },
  /* fall: the page's 10 ms peak of the click alone is -59.8 dB at 40 to 50 ms (the C's, -61.8 dB), a knife-edge of the -60 dB line that
   * the page's low cuts used to keep clear of: the time is pinned from the accepted C instead (0.04 s), the one value not the page's */
  { name: 'the click alone', knob: [127, 0, 0, 0], tempo: 120, fall: 0.04 },
  { name: 'the body alone', knob: [0, 127, 0, 0], tempo: 120 },
  { name: 'the texture alone', knob: [0, 0, 127, 0], tempo: 120 },
  { name: 'the rumble alone', knob: [0, 0, 0, 127], tempo: 120 },
  { name: 'all at 0', knob: [0, 0, 0, 0], tempo: 120 },
  { name: 'the rumble alone at 60 BPM', knob: [0, 0, 0, 127], tempo: 60 }
];
const LETTERS = ['c', 'b', 't', 'r'];

function loadPage(file) {
  const page = fs.readFileSync(file, 'utf8');
  const engine = page.match(/<script>\n\/\* SPDX[\s\S]*?<\/script>/)[0].replace(/<\/?script>/g, '');
  return new Function(engine + '; return { makeCore, makeKickEngine, kickShare, kickTimes };')();
}
function loadPreset(page, file) {
  const list = page.kickShare().read(fs.readFileSync(file, 'utf8'));      /* the page's own reader, as Import Preset */
  if (!list || list.length !== 1) throw new Error(file + ' is not one Kick Craft preset');
  return list[0].values;
}
/* the page's values with each MOD LEVEL from the FM-1's knob: mod = knob * 120 / 127, not rounded. The FM-1's kick has no low cuts (the
 * page's three 30 Hz high-passes of the body and of the click, its HPF knob: app/kick.h dropped them, 2026-12-03): HPF is OFF at every marker */
function valuesAt(base, knob, tempo) {
  const v = Object.assign({}, base);
  for (const name of Object.keys(v)) if (/^hpf[1-5]?$/.test(name)) v[name] = 0;
  LETTERS.forEach((g, k) => { v[g + 'mod'] = knob[k] * 120 / 127; });
  v.bpm = tempo;
  return v;
}

/* one hit at frame 0 from silence: the output (full scale 1) and the body's pitch (the core's hz) after `marks` frames */
function render(page, values, marks) {
  const kick = page.makeKickEngine(RATE), out = new Float32Array(LENGTH), hz = [];
  kick.message({ set: values }); kick.message({ hit: 1 });
  let at = 0;
  for (const mark of marks.concat([LENGTH])) {
    kick.process(out.subarray(at, mark)); at = mark;
    hz.push(kick.core.hz);
  }
  return { out, hz };
}

/* ---- the measures, the same in tests/kick_test.c ---- */
const db = (power) => (power > 0 ? 10 * Math.log10(power) : -999);
function meanSquare(w, from, to) { let a = 0; for (let i = from; i < to; i++) a += w[i] * w[i]; return a / (to - from); }
function windowsDb(w) {
  const size = Math.round(WINDOW * RATE), list = [];
  for (let k = 0; k < WINDOWS; k++) list.push(db(meanSquare(w, k * size, (k + 1) * size)));
  return list;
}
/* seconds after which the 10 ms peak stays 60 dB under the peak of the whole; -1 when it never does in the render */
function fall60(w) {
  let top = 0; for (const v of w) top = Math.max(top, Math.abs(v));
  if (!top) return 0;
  const size = Math.round(WINDOW * RATE); let last = 0;
  for (let i = 0; i < w.length; i += size) {
    let m = 0; for (let j = i; j < Math.min(w.length, i + size); j++) m = Math.max(m, Math.abs(w[j]));
    if (m > top / 1000) last = i + size;
  }
  return last >= w.length ? -1 : last / RATE;
}
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const a = -2 * Math.PI / len;
    for (let i = 0; i < n; i += len) for (let k = 0; k < len / 2; k++) {
      const c = Math.cos(a * k), s = Math.sin(a * k), u = i + k, v = i + k + len / 2;
      const tr = re[v] * c - im[v] * s, ti = re[v] * s + im[v] * c;
      re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti;
    }
  }
}
/* the power of each band over the first FFT_SIZE frames, in dB of full scale (a full-scale sine is -3 dB) */
function bandsDb(w) {
  const re = new Float64Array(FFT_SIZE), im = new Float64Array(FFT_SIZE);
  for (let i = 0; i < FFT_SIZE; i++) re[i] = w[i];
  fft(re, im);
  return BANDS.map(([from, to]) => {
    let e = 0;
    for (let k = 1; k < FFT_SIZE / 2; k++) { const f = k * RATE / FFT_SIZE; if (f >= from && f < to) e += re[k] * re[k] + im[k] * im[k]; }
    return db(2 * e / (FFT_SIZE * FFT_SIZE));
  });
}
const MARKS = [Math.round(0.02 * RATE), Math.round(0.2 * RATE)];
function features(w, hz) {
  return { rms: db(meanSquare(w, 0, Math.floor(SLOT * RATE))), pitch: hz, bands: bandsDb(w), fall: fall60(w), windows: windowsDb(w) };
}

function main() {
  const presetFile = process.argv[2] || path.join(__dirname, 'fm1-grit.kick.json');
  const pageFile = process.argv[3] || '/Users/kevinfilteau/KevinSint/kick-craft/index.html';
  const page = loadPage(pageFile), base = loadPreset(page, presetFile);
  const f = (x) => x.toFixed(4);
  const lines = [];
  lines.push('/* SPDX-License-Identifier: GPL-3.0-only');
  lines.push(' * Copyright (C) 2026 Kevin Sint */');
  lines.push('/* The golden features of tests/kick_test.c, GENERATED by tools/kick_golden.js from Kick Craft\'s engine (makeKickEngine at the FM-1\'s rate)');
  lines.push(' * playing ' + path.basename(presetFile) + ' with its HPF OFF (no low cuts, as the FM-1\'s kick). Do not edit. Levels in dB of full scale (-999: silence),');
  lines.push(' * pitches in Hz, fall in seconds (-1: never). One value is not the page\'s: "the click alone" fall is pinned in CASES (tools/kick_golden.js). */');
  lines.push('');
  lines.push('#define KICK_GOLDEN_FRAMES ' + LENGTH + 'u      /* ' + SECONDS + ' s */');
  lines.push('#define KICK_GOLDEN_SLOT ' + Math.floor(SLOT * RATE) + 'u      /* the overall level is over the first ' + SLOT + ' s */');
  lines.push('#define KICK_GOLDEN_WINDOW ' + Math.round(WINDOW * RATE) + 'u      /* 10 ms */');
  lines.push('#define KICK_GOLDEN_WINDOWS ' + WINDOWS + 'u');
  lines.push('#define KICK_GOLDEN_FFT ' + FFT_SIZE + 'u');
  lines.push('#define KICK_GOLDEN_BANDS ' + BANDS.length + 'u');
  lines.push('#define KICK_GOLDEN_CASES ' + CASES.length + 'u');
  lines.push('static const double kick_golden_band_edges[KICK_GOLDEN_BANDS][2] = { ' + BANDS.map(([a, b]) => '{ ' + a + ', ' + b + ' }').join(', ') + ' };');
  lines.push('static const uint32_t kick_golden_marks[2] = { ' + MARKS.join('u, ') + 'u };      /* the body\'s pitch after these frames: 20 ms and 200 ms */');
  lines.push('');
  lines.push('typedef struct { const char *name; int32_t knob[4]; uint32_t tempo; double rms, pitch[2], bands[KICK_GOLDEN_BANDS], fall; const float *windows; } kick_golden_t;');
  lines.push('');
  const rows = [];
  CASES.forEach((one, number) => {
    const { out, hz } = render(page, valuesAt(base, one.knob, one.tempo), MARKS);
    const m = features(out, hz);
    lines.push('static const float kick_golden_windows_' + number + '[KICK_GOLDEN_WINDOWS] = {');
    for (let i = 0; i < m.windows.length; i += 10) lines.push('    ' + m.windows.slice(i, i + 10).map((x) => x.toFixed(2) + 'f').join(', ') + ',');
    lines.push('};');
    rows.push('    { "' + one.name + '", { ' + one.knob.join(', ') + ' }, ' + one.tempo + 'u, ' + f(m.rms) + ', { ' + m.pitch.slice(0, 2).map(f).join(', ') + ' }, { ' +
      m.bands.map(f).join(', ') + ' }, ' + f(one.fall === undefined ? m.fall : one.fall) + ', kick_golden_windows_' + number + ' },');
  });
  lines.push('');
  lines.push('static const kick_golden_t kick_golden[KICK_GOLDEN_CASES] = {');
  lines.push(...rows);
  lines.push('};');
  process.stdout.write(lines.join('\n') + '\n');
}

module.exports = { RATE, LENGTH, CASES, loadPage, loadPreset, valuesAt, render, features, MARKS, db };
if (require.main === module) main();
