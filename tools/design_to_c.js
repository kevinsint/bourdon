#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Kevin Sint
// Kevin's designs from Macro Craft (its export, a JSON file) -> app/design_table.h, the table that design_apply (app/design.h) plays on the FM-1.
// A file of format 2 holds one voice (design.style). A file of format 3 holds every voice: the live one (design.style, with the top-level together, lfos and layers) and the others on the
// shelf (design.shelf[style]). Each CRAFTED voice of a file is a design of the table; a voice that is not crafted (no link, no name, no rest) stays as the firmware has it.
//   node tools/design_to_c.js [--out FILE] [--app DIR] [DESIGN.json ...]       with no file: tools/designs/*.json, written to app/design_table.h
// What each value of a style is (its name, its place in the controls, its range, its rest) is not written here: tools/design_params.c, built from app/, says it, so that a name or a
// range cannot drift from the firmware's. The page's arithmetic is the one of local/macro_craft/macro.js (program() and runner().run()) without its LFOs: a link goes from `left` to
// `right` by its curve, the links of one value are put together by its Together mode, and the sum is added to the value. A design that has anything this cannot say exactly is
// refused, with the button, the knob and the value that it is about, and nothing is written.
'use strict';
const fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process');

const KEYS = 16, KNOBS = 4, MOST_LINKS = 255, KEY_CHARS = 16, KNOB_CHARS = 8;
const FIXED_FIRST = 7, FIXED_LAST = 9;     // buttons 8 to 10: on the FM-1 every voice's GAIN, filter (the band) and VCA, the same on all (Kevin, 2026-12-08; app/panel.h's PANEL_PLAY_FIXED)
const CURVES = { even: 'DESIGN_EVEN', late: 'DESIGN_LATE', early: 'DESIGN_EARLY' };
const MODES = { add: 'DESIGN_ADD', strongest: 'DESIGN_STRONGEST', average: 'DESIGN_AVERAGE' };
const KINDS = { U8: 'DESIGN_U8', S8: 'DESIGN_S8', LEVEL: 'DESIGN_LEVEL', HOWL_PITCH: 'DESIGN_HOWL_PITCH', U8_LESS: 'DESIGN_U8_LESS', OSC_PITCH: 'DESIGN_OSC_PITCH', OSC_FINE: 'DESIGN_OSC_FINE',
  FB_TIME: 'DESIGN_FB_TIME' };

class Refused extends Error {}
const refuse = (where, what) => { throw new Refused(`${where}: ${what}`); };

// what the firmware says a style has: built from a copy of app/ with the host's compiler. The copy has an empty table, so that a table that does not build (a field that the
// firmware renamed) cannot stop the converter that is to make the new one
const EMPTY_TABLE = '#pragma once\n#include "design.h"\nstatic const design_t *const design_of_style[DESIGN_STYLES] = { 0 };\n';
function styleParams(root, app) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'design-params-')), program = path.join(dir, 'design_params');
  try {
    fs.cpSync(app, path.join(dir, 'app'), { recursive: true });
    fs.writeFileSync(path.join(dir, 'app/design_table.h'), EMPTY_TABLE);
    execFileSync('cc', ['-std=c99', '-w', '-I' + path.join(dir, 'app'), path.join(root, 'tools/design_params.c'), '-o', program], { stdio: ['ignore', 'ignore', 'inherit'] });
    return JSON.parse(execFileSync(program, { encoding: 'utf8' }));
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
}

const whole = value => typeof value === 'number' && Number.isInteger(value);
const held = (value, low, high) => Math.min(high, Math.max(low, value));
const upper = (where, text, most) => {
  if (typeof text !== 'string') refuse(where, 'its name is not text');
  if (text.length > most) refuse(where, `its name "${text}" is longer than ${most} characters (Macro Craft keeps ${most})`);
  if (!/^[\x20-\x7e]*$/.test(text) || /["\\?]/.test(text)) refuse(where, `its name "${text}" has a character that the FM-1's screen or its table cannot take`);
  return text.toUpperCase();
};

// a voice that Kevin made something of in Macro Craft: a link, a button or knob name (any layer), or a rest
const entries = value => value && typeof value === 'object' ? Object.keys(value).length : 0;
const crafted = voice => entries(voice.rest) > 0 || (Array.isArray(voice.layers) ? voice.layers : []).some(layer => (layer.buttons || []).some(button =>
  button.name || (button.knobs || []).some(knob => knob.name || (knob.links || []).length)));

// the voices that Macro Craft has and the FM-1 does not: a test of the page, left out of the table with a note (Kevin's D2, 2026-12-09), so that the other voices of the file still go to the FM-1
const PAGE_ONLY = { 10: 'FLOOR2' };
// a saved export -> its voices: [{ style, rest, together, layers }]. Format 2: the one voice. Formats 3 to 5: the live voice, then each voice of the shelf. Format 5 has GLASS's cable as the FM-1 has
// it (Kevin, 2026-12-21: its Feedback Time in 1/16 frame, its Feedback Filter); a file of before has GLASS's in another form, which Macro Craft converts when it opens it: a crafted GLASS of such a
// file is refused
const GLASS = 2, FORMATS = [2, 3, 4, 5];
function voicesOf(file, saved) {
  const design = saved && saved.design;
  if (!saved || saved.app !== 'Macro Craft') refuse(file, `app is ${JSON.stringify(saved && saved.app)}, not "Macro Craft"`);
  if (!design || typeof design !== 'object') refuse(file, 'it has no design');
  if (!FORMATS.includes(design.v)) refuse(file, `its design is of format ${design.v}: open it in Macro Craft and export it again (format 2 to 5)`);
  const restOf = style => design.rest && design.rest[style];
  const live = { style: design.style, rest: restOf(design.style), together: design.together, layers: design.layers };
  const old = voice => {
    if (design.v < 5 && voice.style === GLASS) refuse(`${file}: style ${GLASS}`, `a GLASS of format ${design.v} has its cable in another form: open it in Macro Craft and export it again (format 5)`);
    return voice;
  };
  if (design.v === 2) return [crafted(live) ? old(live) : live];
  const shelf = design.shelf && typeof design.shelf === 'object' ? design.shelf : {};
  if (String(design.style) in shelf) refuse(`${file}: style ${design.style}`, 'it is the live voice and it is on the shelf too');
  return [live, ...Object.entries(shelf).map(([style, set]) => ({ style: Number(style), rest: restOf(style), together: set && set.together, layers: set && set.layers }))]
    .filter(crafted).map(old).filter(voice => {
      if (!(voice.style in PAGE_ONLY)) return true;
      console.warn(`design_to_c: ${file}: ${PAGE_ONLY[voice.style]} (style ${voice.style}) is a test voice of Macro Craft alone: it is left out, the FM-1 does not have it`);
      return false;
    });
}

// a file -> its designs, one for each voice (a format 2 file: its voice as it is; a format 3 file: each crafted voice). A refusal of a voice of a format 3 file names its style
function convert(file, saved, params) {
  const many = saved && saved.design && saved.design.v >= 3;
  return voicesOf(file, saved).map(voice => convertVoice(many ? `${file}: style ${voice.style}` : file, voice, params));
}

// one voice -> what the table needs
function convertVoice(file, voice, params) {
  const at = text => `${file}: ${text}`;
  if (!whole(voice.style) || voice.style < 0 || voice.style > 9 || !params.styles[voice.style]) refuse(file, `style ${voice.style} has no design (Macro Craft has no BOW)`);
  const style = voice.style, list = params.styles[style], byName = new Map(list.map(p => [p.name, p]));       // the page's Map: a name twice is the last one
  const layers = Array.isArray(voice.layers) ? voice.layers : [];
  if (!layers.length) refuse(file, 'it has no layer');
  layers.slice(1).forEach((layer, n) => (layer.buttons || []).forEach((button, b) => (button.knobs || []).forEach((knob, k) => {
    if ((knob.links || []).length) refuse(at(`layer ${n + 2} "${layer.name}", button ${b + 1}, knob ${k + 1}`), 'links in a layer other than the first: the FM-1 plays the first layer alone');
  })));
  const together = voice.together && typeof voice.together === 'object' ? voice.together : {};
  for (const [name, mode] of Object.entries(together)) {
    if (mode !== 'add' && !(mode in MODES) && mode !== 'last') refuse(at(`Together "${name}"`), `mode ${JSON.stringify(mode)} is not one that Macro Craft has`);
    if (mode === 'last' && byName.has(name)) refuse(at(`Together "${name}"`), 'Last Turned Wins: the FM-1 does not know which knob was turned last');
  }
  // the design's rests (Make It the Rest): where a value is when no link moves it, held to its range as the page holds it (macro.js: params()). The links' moves are from the rest, and the rest's
  // own move from the style's value is the target's `rest` (a value with a rest and no link is a target too). A name the style does not have is not a value of this voice: the page leaves it too
  const rest = voice.rest && typeof voice.rest === 'object' ? voice.rest : {}, restOf = new Map();
  for (const [name, value] of Object.entries(rest)) {
    const param = byName.get(name);
    if (!param) continue;
    if (!whole(value)) refuse(at(`rest of "${name}"`), `it rests at ${value}, which is not a whole number`);
    restOf.set(name, held(value, param.low, param.high));
  }
  const restValue = param => restOf.has(param.name) ? restOf.get(param.name) : param.home;

  const out = { style, keyName: Array(KEYS).fill(''), knobName: Array(KEYS * KNOBS).fill(''), designed: 0n, switched: 0n, freqSlot: 255, freqLeft: 0, freqRight: 0, targets: [], links: [] };
  const targetOf = new Map(), freqKnobs = [];
  const targetFor = param => {             // the place of a value in the table's targets, made the first time
    let target = targetOf.get(param.name);
    if (target === undefined) {
      const oscillator = param.kind === 'OSC_PITCH' || param.kind === 'OSC_FINE', mode = together[param.name] || 'add';
      target = out.targets.length;
      targetOf.set(param.name, target);
      out.targets.push({ field: param.field, kind: param.kind, mode, low: oscillator ? param.low - param.home : param.low, high: oscillator ? param.high - param.home : param.high,
        rest: restValue(param) - param.home, home: param.kind === 'U8' ? param.home : 0, name: param.name });
    }
    return target;
  };
  const buttons = layers[0].buttons || [];
  if (buttons.length > KEYS) refuse(file, `more than ${KEYS} buttons`);
  buttons.forEach((button, b) => {
    if (b >= FIXED_FIRST && b <= FIXED_LAST && (button.name || (button.knobs || []).some(knob => knob.name || (knob.links || []).length)))
      refuse(at(`button ${b + 1}${button.name ? ` "${button.name}"` : ''}`), 'buttons 8 to 10 are the FM-1\'s GAIN, filter and VCA on every voice: a design cannot use them');
    out.keyName[b] = upper(at(`button ${b + 1}`), button.name || '', KEY_CHARS);
    const knobs = button.knobs || [];
    if (knobs.length > KNOBS) refuse(at(`button ${b + 1}`), `more than ${KNOBS} knobs`);
    knobs.forEach((knob, k) => {
      const slot = b * KNOBS + k, where = `button ${b + 1}${button.name ? ` "${button.name}"` : ''}, knob ${k + 1}${knob.name ? ` "${knob.name}"` : ''}`;
      out.knobName[slot] = upper(at(where), knob.name || '', KNOB_CHARS);
      if (out.knobName[slot] || (knob.links || []).length) out.designed |= 1n << BigInt(slot);
      const used = new Set(), moved = [];
      for (const link of knob.links || []) {
        const here = at(`${where}, "${link.param}"`), param = byName.get(link.param);
        if (!param) refuse(here, `the style has no value of this name (style ${style})`);
        if (used.has(link.param)) refuse(here, 'two links of one knob on one value (Macro Craft keeps one)');
        used.add(link.param), moved.push(param);
        if (link.lfo) refuse(here, 'a link with an LFO: motion is not a part of a design on the FM-1');
        if ((link.swing || 0) !== 0 || link.grows) refuse(here, 'a link with a swing: motion is not a part of a design on the FM-1');
        if (!(link.response in CURVES)) refuse(here, `curve ${JSON.stringify(link.response)} is not one that Macro Craft has`);
        if (!whole(link.left) || !whole(link.right)) refuse(here, `left ${link.left} and right ${link.right} must be whole numbers`);
        for (const end of [link.left, link.right])
          if (end < param.low || end > param.high) refuse(here, `${end} is out of its range ${param.low} to ${param.high}`);
        if (param.kind === 'FREQ') {
          if (link.response !== 'even') refuse(here, 'FREQ must be an even link: the FM-1 reads the knob back from the frequency');
          if (link.left >= link.right) refuse(here, `FREQ must go up with the knob (left ${link.left}, right ${link.right}): the FM-1 reads the knob back from the frequency`);
          freqKnobs.push({ slot, where, link });
          continue;
        }
        const target = targetFor(param);
        out.links.push({ slot, target, curve: link.response, left: link.left - restValue(param), right: link.right - restValue(param), name: param.name });
      }
      // a switch: every value this knob moves is discrete, a byte of 2 to 8 places (Kevin, 2026-12-11, and 2026-12-16: "don'T use percentage when it's discreet values for the knobs"):
      // the panel turns it a value a click and the screen says the value's name (design_stepped, design_switch_state: the move is from the style's own value, the target's home)
      if (moved.length && moved.every(param => param.kind === 'U8' && param.high - param.low >= 1 && param.high - param.low <= 7)) out.switched |= 1n << BigInt(slot);
    });
  });
  for (const [name, value] of restOf) {    // a rest with no link: the value is the rest
    const param = byName.get(name);
    if (value === param.home) continue;
    if (param.kind === 'FREQ') {
      if (!freqKnobs.length) refuse(at(`rest of "${name}"`), `it rests at ${value}, and the style's own is ${param.home}: the FM-1's FREQ is the voice's own, played, with no FREQ knob in the design`);
      continue;                             // a FREQ knob sets FREQ itself: its rest is not heard
    }
    targetFor(param);
  }
  if (freqKnobs.length > 1) refuse(at(`${freqKnobs[1].where}, "FREQ"`), `FREQ is on two knobs (${freqKnobs[0].where} too): the FM-1 has one FREQ knob`);
  if (freqKnobs.length) [out.freqSlot, out.freqLeft, out.freqRight] = [freqKnobs[0].slot, freqKnobs[0].link.left, freqKnobs[0].link.right];
  if (out.links.length > MOST_LINKS) refuse(file, `${out.links.length} links: the table keeps ${MOST_LINKS}`);
  if (out.targets.length > MOST_LINKS) refuse(file, `${out.targets.length} values moved: the table keeps ${MOST_LINKS}`);
  for (const t of out.targets)
    if (t.rest < -32768 || t.rest > 32767) refuse(at(`rest of "${t.name}"`), `its move ${t.rest} does not fit the table`);
  for (const link of out.links) for (const end of ['left', 'right'])
    if (link[end] < -32768 || link[end] > 32767) refuse(at(`"${link.name}"`), `its move ${link[end]} does not fit the table`);
  return out;
}

const quote = text => `"${text}"`;
function emit(designs) {
  const lines = ['/* SPDX-License-Identifier: GPL-3.0-only', ' * Copyright (C) 2026 Kevin Sint */',
    '/* MADE BY tools/design_to_c.js FROM tools/designs/<style>.json: do not change it by hand. Kevin\'s designs, from Macro Craft\'s export */',
    '#pragma once', '#include <stddef.h>', '#include "design.h"', ''];
  for (const d of designs) {
    const p = `design_${d.style}`;
    lines.push(`/* style ${d.style} */`, `static const design_target_t ${p}_target[] = {`);
    d.targets.forEach(t => lines.push(`    { (uint16_t)offsetof(drone_voice_controls_t, ${t.field}), ${KINDS[t.kind]}, ${MODES[t.mode]}, ${t.low}, ${t.high}, ${t.rest}, ${t.home} },    /* ${t.name} */`));
    if (!d.targets.length) lines.push('    { 0 },');
    lines.push('};', `static const design_link_t ${p}_link[] = {`);
    d.links.forEach(l => lines.push(`    { ${l.slot}, ${l.target}, ${CURVES[l.curve]}, ${l.left}, ${l.right} },    /* ${l.name} */`));
    if (!d.links.length) lines.push('    { 0 },');
    lines.push('};', `static const design_t ${p} = {`,
      `    .key_name = { ${d.keyName.map(quote).join(', ')} },`, '    .knob_name = {');
    for (let k = 0; k < KEYS; k++) lines.push(`        ${d.knobName.slice(k * KNOBS, k * KNOBS + KNOBS).map(quote).join(', ')},`);
    lines.push('    },', `    .designed = 0x${d.designed.toString(16).padStart(16, '0')}ull, .switched = 0x${d.switched.toString(16).padStart(16, '0')}ull,`,
      `    .freq_slot = ${d.freqSlot === 255 ? 'DESIGN_NO_SLOT' : d.freqSlot}, .freq_left = ${d.freqLeft}, .freq_right = ${d.freqRight},`,
      `    .target = ${p}_target, .targets = ${d.targets.length}, .link = ${p}_link, .links = ${d.links.length},`, '};', '');
  }
  lines.push('static const design_t *const design_of_style[DESIGN_STYLES] = {');
  designs.forEach(d => lines.push(`    [${d.style}] = &design_${d.style},`));
  if (!designs.length) lines.push('    0');
  lines.push('};', '');
  return lines.join('\n');
}

function main(argv) {
  const root = path.resolve(__dirname, '..');
  let out = path.join(root, 'app/design_table.h'), app = path.join(root, 'app'), files = [];
  for (let n = 0; n < argv.length; n++) {
    if (argv[n] === '--out') out = path.resolve(argv[++n]);
    else if (argv[n] === '--app') app = path.resolve(argv[++n]);
    else files.push(path.resolve(argv[n]));
  }
  if (!files.length) {
    const dir = path.join(root, 'tools/designs');
    files = fs.readdirSync(dir).filter(name => name.endsWith('.json')).sort().map(name => path.join(dir, name));
  }
  const params = styleParams(root, app), designs = [];
  for (const file of files) {
    const name = path.basename(file);
    let saved;
    try { saved = JSON.parse(fs.readFileSync(file, 'utf8')); } catch (error) { refuse(name, `it is not JSON (${error.message})`); }
    const made = convert(name, saved, params);
    if (!made.length) console.warn(`design_to_c: ${name}: no voice is crafted in it, so it gives no design`);
    for (const design of made) {
      const tries = saved.view && saved.view.tries && saved.view.tries[design.style];
      if (tries && typeof tries === 'object' && Object.keys(tries).length)       // a try is held on the page, and is no part of the design: the FM-1 does not play it
        console.warn(`design_to_c: WARNING: ${name}: style ${design.style}: the page held ${Object.keys(tries).map(key => `"${key}" at ${tries[key]}`).join(', ')} as a try; a try is not in the design, so the FM-1 does not play it (Make It the Rest keeps it)`);
      if (designs.some(d => d.style === design.style)) refuse(name, `style ${design.style} is designed by another file too`);
      designs.push(design);
    }
  }
  designs.sort((a, b) => a.style - b.style);
  fs.writeFileSync(out, emit(designs));
  console.log(`design_to_c: ${designs.map(d => `style ${d.style}: ${d.targets.length} values, ${d.links.length} links`).join('; ') || 'no design'} -> ${path.relative(process.cwd(), out) || out}`);
}
if (require.main === module) {
  try { main(process.argv.slice(2)); } catch (error) {
    if (!(error instanceof Refused)) throw error;
    console.error('design_to_c: refused: ' + error.message);
    process.exit(1);
  }
}
module.exports = { convert, emit, styleParams };
