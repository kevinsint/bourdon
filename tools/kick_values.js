/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The KICK's values: Kick Craft's preset as whole numbers for app/kick.h. Every unit is the page's own (its kickTimes functions and the
 * constants of its makeCore, read from the page file), at the FM-1's rate, so a preset tuned again on the page is one command:
 *   node tools/kick_values.js tools/fm1-grit.kick.json /Users/kevinfilteau/KevinSint/kick-craft/index.html > app/kick_values.h
 * The FM-1 plays one preset whose four MOD LEVELs each have 3 markers: from marker 1 to 2 (the knob's lower half) only the part's level
 * knob moves; from marker 2 to 3 (the upper half) every knob of the part moves with one scalar s, 0 .. 1. So each value the engine needs
 * is a table over s (KICK_S_POINTS points, a straight line between) or a constant, and the engine has no pow, exp or division a frame.
 * This refuses a preset the engine cannot play as the page does (a knob that is not a function of s, a click mode, a drive type...). */
'use strict';
const fs = require('node:fs');
const path = require('node:path');

const RATE = 24e6 / 544;              /* the FM-1's rate */
const S_POINTS = 65;                  /* s = i / 64 */
const BENT_ROWS = 17, BENT_COLS = 65; /* the attack curves: s = r / 16, u = c / 64 */
const EVERY = [1, 2, 4, 8];           /* the rates the texture and the rumble may run at: one frame in 1, 2, 4 or 8 */
const DELAY_ROOM_BPM = 40;            /* the DELAY line holds 1/8 bar down to this tempo */
const PARTS = [['CLICK', 'c', 'click'], ['BODY', 'b', 'level'], ['TEXTURE', 't', 'tex'], ['RUMBLE', 'r', 'rumble']];

const presetFile = process.argv[2] || path.join(__dirname, 'fm1-grit.kick.json');
const pageFile = process.argv[3] || '/Users/kevinfilteau/KevinSint/kick-craft/index.html';
const pageText = fs.readFileSync(pageFile, 'utf8');
const engine = pageText.match(/<script>\n\/\* SPDX[\s\S]*?<\/script>/)[0].replace(/<\/?script>/g, '');
const { kickTimes, kickShare } = new Function(engine + '; return { kickTimes, kickShare };')();
const T = kickTimes();
const list = kickShare().read(fs.readFileSync(presetFile, 'utf8'));
if (!list || list.length !== 1) throw new Error(presetFile + ' is not one Kick Craft preset');
const preset = list[0];
/* the page's constants that are not in kickTimes: read from its makeCore, so that they cannot drift */
const constant = (re) => { const m = engine.match(re); if (!m) throw new Error('the page has no ' + re); return JSON.parse(m[1]); };
const ECHO = constant(/var ECHO = (\[[^\]]*\])/);
const TEX_ECHO = constant(/var TEX_ECHO = (\[[^\]]*\])/);
const TEX_PASS = constant(/TEX_PASS = (\[[^\]]*\])/);

const fail = (text) => { throw new Error(preset.name + ': ' + text + ' (app/kick.h cannot play it as the page does)'); };
const v = preset.values;
for (const [, g] of PARTS) if (v[g + 'pts'] !== 1) fail(g + 'pts is ' + v[g + 'pts'] + ', not 1 (3 markers)');
/* every knob of a part: the names that have a value at marker 1 */
const KNOBS = {
  c: ['click', 'mode', 'tone', 'tune', 'snap', 'bend', 'cattack', 'ccurve', 'noise'],
  b: ['level', 'attack', 'acurve', 'decay', 'drive', 'type', 'phase', 'hpf', 'pitch', 'depth', 'sweep', 'curve'],
  t: ['tex', 'tattack', 'tdecay', 'tcurve', 'topen', 'tnoise', 'trev', 'tsize', 'tlow', 'thigh'],
  r: ['rumble', 'rlen', 'dark', 'grit', 'rattack', 'rphase', 'reverb', 'size', 'delay', 'ddiv', 'dfbk', 'lper', 'lphase', 'lshape', 'llevel', 'ldark']
};
for (const [, g, level] of PARTS)
  for (const knob of KNOBS[g]) {
    if (typeof v[knob + 1] !== 'number' || typeof v[knob + 3] !== 'number') fail(knob + ' has no value at each marker');
    if (knob !== level && v[knob + 1] !== v[knob + 2]) fail(knob + ' moves from marker 1 to 2: only the level knob may');
  }
const same = (knob, want) => { for (let k = 1; k <= 3; k++) if (v[knob + k] !== (want === undefined ? v[knob + 1] : want)) fail(knob + ' is not ' + (want === undefined ? 'the same at each marker' : want)); };
same('mode', 0); same('type', 0); same('hpf', 1); same('lshape', 0); same('ldark', 0); same('phase');
same('rlen'); same('ddiv'); same('lper');
for (let k = 1; k <= 3; k++) if (v['drive' + k] < 16) fail('drive is under 16 at marker ' + k + ': its dry share is not 0');
for (const vol of ['bvol', 'cvol', 'tvol', 'rvol']) if (typeof v[vol] !== 'number') fail(vol + ' is missing');

/* a knob's value at s (marker 2 to 3) and at f (marker 1 to 2), through the page's own morph */
const at = (g, s) => Object.assign({}, v, { [g + 'mod']: 60 + 60 * s });
const knobAt = (g, knob, s) => T.morph(at(g, s), knob, g);
const fadeAt = (g, knob, f) => T.morph(Object.assign({}, v, { [g + 'mod']: 60 * f }), knob, g);
const sOf = (i) => i / (S_POINTS - 1);

const int = (x, what) => { const n = Math.round(x); if (!Number.isFinite(n) || n > 2147483647 || n < -2147483648) throw new Error(what + ' is out of int32: ' + x); return n; };
const uint = (x, what) => { const n = Math.round(x); if (!Number.isFinite(n) || n > 4294967295 || n < 0) throw new Error(what + ' is out of uint32: ' + x); return n; };
const Q = (bits) => 2 ** bits;
const out = [];
const line = (text) => out.push(text);
function table(type, name, values, note) {
  line('static const ' + type + ' ' + name + '[' + values.length + '] = {      /* ' + note + ' */');
  for (let i = 0; i < values.length; i += 12) line('    ' + values.slice(i, i + 12).map((x) => (type === 'uint32_t' ? x + 'u' : String(x))).join(', ') + ',');
  line('};');
}
function sTable(type, name, fn, note) {
  const make = type === 'uint32_t' ? uint : int;
  table(type, name, Array.from({ length: S_POINTS }, (_, i) => make(fn(sOf(i)), name)), note);
}
function grid(name, fn, note) {      /* [BENT_ROWS][BENT_COLS] of Q15 */
  line('static const int16_t ' + name + '[' + BENT_ROWS + '][' + BENT_COLS + '] = {      /* ' + note + ' */');
  for (let r = 0; r < BENT_ROWS; r++) {
    const row = Array.from({ length: BENT_COLS }, (_, c) => int(fn(r / (BENT_ROWS - 1), c / (BENT_COLS - 1)) * 32767, name));
    line('    { ' + row.join(', ') + ' },');
  }
  line('};');
}
const bent = (u, bend) => (Math.abs(bend) < 0.01 ? u : (1 - Math.exp(-bend * u)) / (1 - Math.exp(-bend)));      /* the page's bent() */

line('/* SPDX-License-Identifier: GPL-3.0-only');
line(' * Copyright (C) 2026 Kevin Sint */');
line('/* GENERATED by tools/kick_values.js from ' + path.basename(presetFile) + ' ("' + preset.name + '") and Kick Craft\'s engine: do not edit.');
line(' *   node tools/kick_values.js tools/fm1-grit.kick.json /Users/kevinfilteau/KevinSint/kick-craft/index.html > app/kick_values.h');
line(' * Q15 is a fraction of 32768, Q12 of 4096, Q24 of 2^24; a "step" is a phase step, 2^32 a cycle. Rates per frame are at the FM-1\'s');
line(' * 44117.647 Hz; the texture\'s and the rumble\'s are at their own rate, one frame in KICK_TEXTURE_EVERY or KICK_RUMBLE_EVERY. */');
line('#ifndef KICK_VALUES_H');
line('#define KICK_VALUES_H');
line('');
line('#define KICK_S_POINTS ' + S_POINTS + 'u      /* each table over s has a point at s = i / 64 */');
line('#define KICK_BENT_ROWS ' + BENT_ROWS + 'u');
line('#define KICK_BENT_COLS ' + BENT_COLS + 'u');
line('');

/* ---- the shapes: no preset in them ---- */
line('/* the shapes, the same for any preset */');
table('int16_t', 'kick_sine', Array.from({ length: 513 }, (_, i) => int(Math.sin(2 * Math.PI * i / 512) * 32767, 'sine')), 'sin(2 pi i / 512) in Q15, one cycle and the first point again');
table('int16_t', 'kick_tanh', Array.from({ length: 385 }, (_, i) => int(Math.tanh(i / 64) * 32767, 'tanh')), 'tanh(i / 64) in Q15: 0 .. 6');
table('int16_t', 'kick_soft', Array.from({ length: 641 }, (_, i) => int(Math.tanh(0.7 * i / 64) * 32767, 'soft')), 'tanh(0.7 i / 64) in Q15: the mix\'s soft top, 0 .. 10');
table('int32_t', 'kick_exp', Array.from({ length: 513 }, (_, i) => int(Math.exp(-i / 32) * Q(30), 'exp')), 'exp(-i / 32) in 1/2^30: 0 .. 16');
table('int32_t', 'kick_exp2', Array.from({ length: 65 }, (_, i) => int(2 ** (i / 64) * Q(14), 'exp2')), '2^(i / 64) in 1/2^14');
line('');

/* ---- constants at the full rate ---- */
const voiceLife = (s) => {
  const decay = T.decay(knobAt('b', 'decay', s)), attack = T.attack(knobAt('b', 'attack', s));
  return { body: attack + 3 * decay };
};
line('/* at the full rate */');
line('#define KICK_HP_A ' + int((1 - (1 - 2 * Math.PI * 30 / RATE)) * Q(15), 'hp') + '      /* the three 30 Hz low cuts of the body and of the click: 1 - keep, keep = 1 - 2 pi 30 / rate (the page\'s) */');
line('#define KICK_FADE_STEP ' + int(Q(23) / (0.002 * RATE), 'fade') + '      /* the voice before a hit fades in 2 ms: Q23 a frame */');
line('#define KICK_NOISE_RATE ' + int(Q(24) / (0.003 * RATE), 'noise rate') + 'u      /* the click\'s noise falls as exp(-t / 3 ms): Q24 a frame */');
line('#define KICK_LIFE_MORE ' + Math.floor(0.05 * RATE) + 'u      /* a voice lives 50 ms more than its longest part */');
line('#define KICK_BODY_PHASE ' + uint((v.phase1 / 128) * Q(32) % Q(32), 'phase') + 'u      /* PHASE: where the body\'s sine starts */');
line('');

/* each part's level: from marker 1 to 2 a line from LEVEL_FROM to the table's first point, then the table over s */
const levelOf = {
  c: (x) => x / 127 * v.cvol / 127,
  b: (x) => x / 127 * v.bvol / 127,
  t: (x) => x / 127 * v.tvol / 127,
  r: (x) => x / 127 * 1.2 * v.rvol / 127
};
line('/* each part\'s level, in the FM-1\'s order (click, body, texture, rumble), in Q15 (the rumble\'s is 1.2 at its top: Q14 there).');
line(' * The click\'s is its LEVEL (it moves the noise too), the body\'s its LEVEL (after what it feeds), the texture\'s and the rumble\'s their LEVEL. */');
const levelScale = (g) => (g === 'r' ? Q(14) : Q(15));
line('static const int32_t kick_level_from[4] = { ' + PARTS.map(([, g, knob]) => int(levelOf[g](fadeAt(g, knob, 0)) * levelScale(g), 'level from')).join(', ') + ' };');
line('static const int32_t kick_level[4][' + S_POINTS + '] = {');
for (const [, g, knob] of PARTS) {
  const values = Array.from({ length: S_POINTS }, (_, i) => int(levelOf[g](knobAt(g, knob, sOf(i))) * levelScale(g), 'level'));
  line('    { ' + values.join(', ') + ' },');
}
line('};');
line('');

/* ---- the body ---- */
line('/* the body (DECAY, ATTACK and the pitch\'s fall are times from the hit: their rates are Q24 of "u" a frame, u = t / time) */');
const note = (s) => 16.3516 * Math.pow(2, knobAt('b', 'pitch', s) / 12);
sTable('uint32_t', 'kick_body_note', (s) => note(s) / RATE * Q(32), 'the note: its phase step');
sTable('int32_t', 'kick_body_oct', (s) => knobAt('b', 'sweep', s) / 127 * 5 * Q(12), 'SWEEP: octaves above the note at the hit, Q12');
sTable('int32_t', 'kick_body_snap', (s) => knobAt('b', 'curve', s) / 127 * Q(15), 'PITCH CURVE: the share of the snap, Q15');
sTable('uint32_t', 'kick_body_depth_rate', (s) => Q(24) / (T.depth(knobAt('b', 'depth', s)) * RATE), 'DEPTH: u of the pitch\'s fall');
sTable('uint32_t', 'kick_body_decay_rate', (s) => Q(24) / (T.decay(knobAt('b', 'decay', s)) / 5 * RATE), 'DECAY: u of exp(-u), tau = DECAY / 5');
sTable('uint32_t', 'kick_body_attack_rate', (s) => Q(24) / (T.attack(knobAt('b', 'attack', s)) * RATE), 'ATTACK: u of its curve');
sTable('int32_t', 'kick_body_g1', (s) => (1 + 4 * knobAt('b', 'drive', s) / 127) * Q(12), 'DRIVE: the gain into the tanh, Q12');
sTable('int32_t', 'kick_body_g2', (s) => (1 + 2 * knobAt('b', 'drive', s) / 127) * Q(12), 'DRIVE: the gain into the fold, Q12');
sTable('uint32_t', 'kick_body_life', (s) => voiceLife(s).body * RATE, 'ATTACK + 3 DECAY in frames');
grid('kick_body_bent', (s, u) => bent(u, 5 - knobAt('b', 'acurve', s) / 127 * 15), 'ATK CURVE: the attack\'s level at u (column / 64) for s = row / 16, Q15');
line('');

/* ---- the click ---- */
line('/* the click: its own sine and sweep, its ATTACK then SNAP, and a burst of low-passed noise */');
const clickTime = (s) => T.snap(knobAt('c', 'snap', s)), clickAttack = (s) => T.clickAttack(knobAt('c', 'cattack', s));
sTable('uint32_t', 'kick_click_step', (s) => T.tune(knobAt('c', 'tune', s)) / RATE * Q(32), 'TUNE: its phase step');
sTable('int32_t', 'kick_click_oct', (s) => knobAt('c', 'bend', s) / 127 * 5 * Q(12), 'SWEEP: octaves, Q12');
sTable('int32_t', 'kick_click_snap', (s) => knobAt('c', 'ccurve', s) / 127 * Q(15), 'PITCH CURVE, Q15');
sTable('uint32_t', 'kick_click_sweep_rate', (s) => Q(24) / (clickTime(s) * 0.4 * RATE), 'the sweep is done at 0.4 of SNAP');
sTable('uint32_t', 'kick_click_attack_rate', (s) => (clickAttack(s) ? Q(24) / (clickAttack(s) * RATE) : 0), 'ATTACK (0: at once)');
sTable('uint32_t', 'kick_click_decay_rate', (s) => Q(24) / (clickTime(s) / 5 * RATE), 'SNAP: u of exp(-u), tau = SNAP / 5');
sTable('uint32_t', 'kick_click_decay_from', (s) => clickAttack(s) / (clickTime(s) / 5) * Q(24), 'ATTACK / tau, Q24: the fall\'s u starts there');
sTable('int32_t', 'kick_click_noise_gain', (s) => knobAt('c', 'noise', s) / 127 * 2.5 * Q(12), 'NOISE, Q12 (times the click\'s level)');
sTable('int32_t', 'kick_click_noise_a', (s) => (1 - Math.exp(-2 * Math.PI * T.tone(knobAt('c', 'tone', s)) / RATE)) * Q(14), 'TONE: the noise\'s low-pass, 1 - keep, Q14');
sTable('uint32_t', 'kick_click_life', (s) => (clickAttack(s) + 3 * clickTime(s)) * RATE, 'ATTACK + 3 SNAP in frames');
line('');

/* ---- the texture, at the full rate ---- */
line('/* the texture: the gate\'s times (a frame), its OPEN, NOISE, REVERB and the four echoes\' way back */');
const texAttack = (s) => T.textureAttack(knobAt('t', 'tattack', s)), texDecay = (s) => T.textureDecay(knobAt('t', 'tdecay', s));
sTable('uint32_t', 'kick_texture_attack_rate', (s) => (texAttack(s) ? Q(24) / (texAttack(s) * RATE) : 0), 'ATTACK (0: at once)');
sTable('uint32_t', 'kick_texture_decay_rate', (s) => Q(24) / (texDecay(s) * RATE), 'DECAY');
sTable('uint32_t', 'kick_texture_life', (s) => texDecay(s) * RATE, 'DECAY in frames');
grid('kick_texture_bent', (s, u) => 1 - bent(u, 5 - knobAt('t', 'tcurve', s) / 127 * 15), 'DCY CURVE: the gate at u (column / 64) for s = row / 16, Q15');
sTable('int32_t', 'kick_texture_open', (s) => Math.log2(T.textureOpen(knobAt('t', 'topen', s)) / 30) * Q(12), 'OPEN: octaves above 30 Hz, Q12');
sTable('int32_t', 'kick_texture_noise', (s) => knobAt('t', 'tnoise', s) / 127 * 3 * Q(13), 'NOISE, Q13');
/* LOW CUT is off at 0 (the page skips it): its share, 0 at s = 0 and 1 from the next point on, so that it fades in and out with no step */
sTable('int32_t', 'kick_texture_low_on', (s) => (knobAt('t', 'tlow', s) > 0 ? Q(15) : 0), 'LOW CUT on: its share, Q15');
sTable('int32_t', 'kick_texture_reverb', (s) => knobAt('t', 'trev', s) / 127 * Q(15), 'REVERB, Q15');
line('static const int32_t kick_texture_back[4][' + S_POINTS + '] = {      /* SIZE: each echo\'s way back, -60 dB after SIZE, Q15 */');
for (let k = 0; k < 4; k++) line('    { ' + Array.from({ length: S_POINTS }, (_, i) => int(Math.pow(0.001, TEX_ECHO[k] / T.textureSize(knobAt('t', 'tsize', sOf(i)))) * Q(15), 'back')).join(', ') + ' },');
line('};');
line('');

/* ---- the rumble, at the full rate ---- */
line('/* the rumble: GRIT, REVERB, SIZE, the DELAY\'s mix and way back, PHASE, the LFO\'s depth and start */');
const grit = (s) => 1 + knobAt('r', 'grit', s) / 127 * 11;
sTable('int32_t', 'kick_rumble_grit', (s) => grit(s) * Q(11), 'GRIT: the gain into the tanh, Q11');
sTable('int32_t', 'kick_rumble_grit_scale', (s) => Q(15) / Math.sqrt(grit(s)), '1 / sqrt(GRIT), Q15');
sTable('int32_t', 'kick_rumble_reverb', (s) => knobAt('r', 'reverb', s) / 127 * Q(15), 'REVERB, Q15');
line('static const int32_t kick_rumble_back[4][' + S_POINTS + '] = {      /* SIZE: each echo\'s way back, Q15 */');
for (let k = 0; k < 4; k++) line('    { ' + Array.from({ length: S_POINTS }, (_, i) => int(Math.pow(0.001, ECHO[k] / T.size(knobAt('r', 'size', sOf(i)))) * Q(15), 'back')).join(', ') + ' },');
line('};');
sTable('int32_t', 'kick_rumble_echo_back', (s) => knobAt('r', 'dfbk', s) / 127 * 0.9 * Q(15), 'DLY BACK, Q15');
sTable('int32_t', 'kick_rumble_echo_mix', (s) => knobAt('r', 'delay', s) / 127 * Q(15), 'DELAY: the repeats\' share, Q15');
sTable('int32_t', 'kick_rumble_phase', (s) => knobAt('r', 'rphase', s) / 128 * Q(12), 'PHASE: a share of the body\'s cycle, Q12');
sTable('int32_t', 'kick_rumble_lfo_level', (s) => knobAt('r', 'llevel', s) / 127 * Q(15), 'LFO LEVEL, Q15');
sTable('uint32_t', 'kick_rumble_lfo_from', (s) => (knobAt('r', 'lphase', s) / 128 * Q(32)) % Q(32), 'LFO PHASE: where the LFO starts at a hit');
line('');

/* ---- what depends on the texture's and the rumble's rate ---- */
const tempoFree = (bars) => bars * 240;      /* seconds at 1 BPM */
for (const [which, NAME] of [['texture', 'TEXTURE'], ['rumble', 'RUMBLE']]) {
  EVERY.forEach((every, k) => {
    const rate = RATE / every;
    line((k === 0 ? '#if' : '#elif') + ' KICK_' + NAME + '_EVERY == ' + every);
    line('#define KICK_' + NAME + '_SMOOTH ' + int((1 - Math.exp(-1 / (0.0015 * rate))) * Q(15), 'smooth') + '      /* a 1.5 ms smoothing at its rate, Q15 */');
    line('#define KICK_' + NAME + '_DAMP ' + int((1 - Math.pow(0.35, 48000 / rate)) * Q(15), 'damp') + '      /* each echo\'s damping, 1 - keep, Q15 */');
    if (which === 'texture') {
      line('static const uint32_t kick_texture_lines[4] = { ' + TEX_ECHO.map((x) => Math.round(x * rate) + 'u').join(', ') + ' };');
      line('static const uint32_t kick_pass_lines[2] = { ' + TEX_PASS.map((x) => Math.round(x * rate) + 'u').join(', ') + ' };');
      line('#define KICK_TEXTURE_ROOM ' + TEX_ECHO.reduce((a, x) => a + Math.round(x * rate), 0) + 'u');
      line('#define KICK_PASS_ROOM ' + TEX_PASS.reduce((a, x) => a + Math.round(x * rate), 0) + 'u');
      table('int32_t', 'kick_texture_keep', Array.from({ length: 145 }, (_, i) => int((1 - Math.exp(-2 * Math.PI * 30 * 2 ** (i / 16) / rate)) * Q(15), 'keep')), 'the gate\'s low-pass at 30 Hz * 2^(i / 16): 1 - keep, Q15');
      sTable('int32_t', 'kick_texture_low_a', (s) => (1 - Math.exp(-2 * Math.PI * T.textureLow(knobAt('t', 'tlow', s)) / rate)) * Q(15), 'LOW CUT: 1 - keep, Q15');
      sTable('int32_t', 'kick_texture_high_a', (s) => (knobAt('t', 'thigh', s) < 127 ? (1 - Math.exp(-2 * Math.PI * T.textureHigh(knobAt('t', 'thigh', s)) / rate)) * Q(15) : Q(15)), 'HIGH CUT: 1 - keep (32768: off), Q15');
    } else {
      const lates = Array.from({ length: S_POINTS }, (_, i) => Array.from({ length: S_POINTS }, (_, j) => Math.floor(knobAt('r', 'rphase', sOf(i)) / 128 / note(sOf(j)) * rate)));
      const lateMost = Math.max(...lates.flat());
      line('static const uint32_t kick_rumble_lines[4] = { ' + ECHO.map((x) => Math.round(x * rate) + 'u').join(', ') + ' };');
      line('#define KICK_RUMBLE_ROOM ' + ECHO.reduce((a, x) => a + Math.round(x * rate), 0) + 'u');
      line('#define KICK_LATE_ROOM ' + (lateMost + 2) + 'u      /* PHASE: its longest delay + 2 */');
      line('#define KICK_DELAY_ROOM ' + (Math.floor(tempoFree(T.delayBars[v.ddiv1]) / DELAY_ROOM_BPM * rate) + 2) + 'u      /* the DELAY holds its time down to ' + DELAY_ROOM_BPM + ' BPM */');
      line('#define KICK_DELAY_BEATS ' + uint(tempoFree(T.delayBars[v.ddiv1]) * rate * 16, 'delay') + 'u      /* the DELAY in samples at 1 BPM, times 16 */');
      line('#define KICK_LENGTH_BEATS ' + uint(tempoFree(T.lengths[v.rlen1]) * rate, 'length') + 'u      /* LENGTH in samples at 1 BPM */');
      line('#define KICK_LFO_BEATS ' + uint(Q(32) * T.lfoPerBar[v.lper1] / (tempoFree(1) * rate) * 256, 'lfo') + 'u      /* the LFO\'s phase step at 1 BPM, times 256 */');
      sTable('int32_t', 'kick_rumble_dark_a', (s) => (1 - Math.exp(-2 * Math.PI * T.dark(knobAt('r', 'dark', s)) / rate)) * Q(15), 'DARK: each low-pass\'s 1 - keep, Q15');
      sTable('uint32_t', 'kick_rumble_attack_rate', (s) => Q(24) / (T.rumbleAttack(knobAt('r', 'rattack', s)) * rate), 'ATTACK: u of its rise, Q24 a step');
      sTable('int32_t', 'kick_body_period', (s) => rate / note(s) * 256, 'the body\'s cycle in steps of the rumble, Q8 (for PHASE)');
    }
  });
  line('#else');
  line('#error "KICK_' + NAME + '_EVERY must be 1, 2, 4 or 8"');
  line('#endif');
  line('');
}
line('#endif');
process.stdout.write(out.join('\n') + '\n');
