// What the screens show in their build menu icons (assets/boards): a Board as HypermonitorsFaces draws it, with fewer and larger tiles so it
// reads at 85 px. Run: node scripts/make-boards.mjs, then make-models.py   (see make-banner.mjs for what it needs)
import {mkdirSync, readFileSync} from 'node:fs';
import {draw} from './brand.mjs';
const FONT = process.env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const GREEN = '#5fbf6a', ORANGE = '#e8963c', RED = '#e5483a';
// A tile fills its grid area (rows / columns); u is its text size. A graph has points, an alarm is red all over, a bar has a share.
const wave = (k, rise) => Array.from({length: 40}, (_, i) => Math.sin(i * .42 + k) * .5 + Math.sin(i * .17 + k * 2) * .6 + i / 40 * rise);
const graph = (values, colour) => { const low = Math.min(...values), high = Math.max(...values), at = values.map((v, i) => `${i * 400 / 39},${8 + (high - v) / (high - low) * 84}`).join(' ');
  return `<svg viewBox="0 0 400 100" preserveAspectRatio=none style="position:absolute;inset:0;width:100%;height:100%"><polyline fill=none stroke="${colour}" stroke-width=7 stroke-linejoin=round vector-effect=non-scaling-stroke points="${at}"/></svg>`; };
const tile = (area, u, name, value, {unit = '', bar, points, alarm, colour = bar >= .9 ? GREEN : ORANGE} = {}) => `<div style="grid-area:${area};min-height:0;min-width:0;overflow:hidden;box-sizing:border-box;display:flex;flex-direction:column;
  padding:${u * .5}px ${u * .7}px ${u * .65}px;background:${alarm ? '#3a100c' : '#17191c'};border:${u * .1}px solid ${alarm ? RED : '#3a3d42'};border-radius:${u * .15}px">
  <div style="font-size:${u}px;line-height:1.25;color:${alarm ? '#ffb4aa' : '#adadad'}">${name}</div>
  <div style="font-size:${u * 2.3}px;line-height:1.1;color:${alarm ? '#ff6a5a' : '#fff'}">${value}<span style="font-size:${u}px;color:#adadad;margin-left:${u * .3}px">${unit}</span></div>
  ${points ? `<div style="flex:1;position:relative;margin-top:${u * .3}px;background:#0b0c0d">${graph(points, colour)}</div>` : ''}
  ${bar == null ? '' : `<div style="margin-top:auto;flex:none;height:${u * .55}px;background:#3a3d42"><div style="width:${bar * 100}%;height:100%;background:${alarm ? RED : colour}"></div></div>`}</div>`;
const head = (u, left, right = '') => `<div style="display:flex;justify-content:space-between;align-items:center;font-size:${u}px;line-height:1.5;padding:0 ${u * .5}px;background:#2b2e33;border-bottom:${u * .12}px solid ${ORANGE};color:#fff"><span>${left}</span><span style="color:${GREEN}">${right}</span></div>`;
const board = (width, height, top, grid, gap, tiles) => [width, height, `<div style="width:${width}px;height:${height}px;box-sizing:border-box;background:#0f1012;font-family:Plate;font-weight:700;display:flex;flex-direction:column">${top}
  <div style="flex:1;min-height:0;display:grid;grid-template:${grid};gap:${gap}px;padding:${gap}px">${tiles.join('')}</div></div>`, 2];
const g = {unit: 'MW', bar: .72, colour: GREEN};
mkdirSync(new URL('../assets/boards', import.meta.url), {recursive: true});
await draw(Object.fromEntries(Object.entries({
  Monitor: board(800, 400, '', '1fr/1fr', 10, [tile('1/1', 62, 'Iron Plate', '720', {unit: '/min', bar: .92})]),
  Handheld: board(750, 500, head(50, 'Pinned', '●'), '1fr 1fr/1fr 1fr', 14, [tile('1/1', 34, 'Wire', '86', {bar: .2, alarm: true}), tile('1/2', 34, 'Iron Ingots', '1,140', {bar: .95}),
    tile('2/1', 34, 'Main grid', '1,820', {unit: 'MW', bar: .7}), tile('2/2', 34, 'Fuel', '480', {bar: .8})]),
  Screen: board(760, 560, head(48, 'Main factory', '●'), '1.35fr 1fr/1fr 1fr', 14, [tile('1/1/2/3', 34, 'Iron Ingots', '1,140', {unit: '/min', points: wave(1, 1.6)}),
    tile('2/1', 34, 'Plates', '720', {bar: .93}), tile('2/2', 34, 'Wire', '86', {bar: .2, alarm: true})]),
  ScreenLarge: board(1170, 570, head(56, 'Main factory', '●'), '1fr 1fr/2fr 1fr 1fr', 16, [tile('1/1/3/2', 50, 'Iron Ingots', '1,140', {unit: '/min', points: wave(1, 1.6)}),
    tile('1/2/2/4', 40, 'Main grid', '1,820', g), tile('2/2', 40, 'Fuel', '480', {bar: .8}), tile('2/3', 40, 'Wire', '86', {bar: .2, alarm: true})]),
  ScreenHuge: board(1580, 780, head(66, 'Main factory', '●'), '1.35fr 1fr/repeat(6,1fr)', 18, [tile('1/1/2/4', 52, 'Main grid', '1,820', {unit: 'MW', points: wave(4, .6), colour: GREEN}),
    tile('1/4/2/7', 52, 'Iron Ingots', '1,140', {unit: '/min', points: wave(1, 1.6)}),
    tile('2/1/3/3', 48, 'Fuel', '480', {unit: 'm³', bar: .8}), tile('2/3/3/5', 48, 'Wire', '86', {bar: .2, alarm: true}), tile('2/5/3/7', 48, 'Plates', '3,120', {bar: .95})]),
  ScreenGiant: board(1590, 790, head(56, 'Main factory', '●'), '1fr 1fr 1fr/repeat(4,1fr)', 14, [tile('1/1/3/3', 52, 'Main grid', '1,820', {unit: 'MW', points: wave(4, .6), colour: GREEN}),
    tile('1/3/2/5', 40, 'Iron Ingots', '1,140', {unit: '/min', bar: .92}), tile('2/3', 40, 'Wire', '86', {bar: .2, alarm: true}), tile('2/4', 40, 'Fuel', '480', {bar: .8}),
    tile('3/1', 40, 'Coal', '600', {bar: 1}), tile('3/2', 40, 'Water', '310', {bar: .78}), tile('3/3/4/5', 40, 'Plates', '3,120', {bar: .65})]),
  ScreenStrip: [1560, 160, `<div style="width:1560px;height:160px;box-sizing:border-box;background:#0f1012;font:700 84px/1 Plate;display:grid;grid-template-columns:repeat(3,1fr);gap:12px;padding:10px">${[['Iron', '1,140', GREEN], ['Wire', '86', RED], ['Fuel', '480', ORANGE]].map(([n, v, c]) =>
    `<div style="display:flex;align-items:center;justify-content:space-between;padding:0 26px;background:${c === RED ? '#3a100c' : '#17191c'};border-bottom:20px solid ${c}"><span style="font-size:58px;color:${c === RED ? '#ffb4aa' : '#adadad'}">${n}</span><span style="color:${c === RED ? '#ff6a5a' : '#fff'}">${v}</span></div>`).join('')}</div>`, 1],
}).map(([name, page]) => [`../../assets/boards/${name}.png`, page])), `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${readFileSync(FONT, 'base64')});font-weight:700}`);
