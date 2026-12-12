// The report on the antenna that is connected to a running MafiaVNA64: the measured reflection read over
// the USB console, what follows from it, and the whole thing as one HTML file.
// SPDX-License-Identifier: GPL-3.0-or-later
import { command } from './remote.js';

const Z0 = 50;
/* video channels, MHz: the tables of the device (fw/dt/dt_port.c) */
const TABLES = [
  { band: 5.8, rows: [
    ['A', 5865, 5845, 5825, 5805, 5785, 5765, 5745, 5725], ['B', 5733, 5752, 5771, 5790, 5809, 5828, 5847, 5866],
    ['E', 5705, 5685, 5665, 5645, 5885, 5905, 5925, 5945], ['F', 5740, 5760, 5780, 5800, 5820, 5840, 5860, 5880],
    ['R', 5658, 5695, 5732, 5769, 5806, 5843, 5880, 5917], ['L', 5362, 5399, 5436, 5473, 5510, 5547, 5584, 5621],
    ['X', 4990, 5020, 5050, 5080, 5110, 5140, 5170, 5200]] },
  { band: 1.2, rows: [['CH', 1080, 1120, 1160, 1200, 1240, 1280, 1320, 1360]] },
];

const TXT = {
  en: {
    title: 'Antenna report', antenna: 'Antenna', best: 'Best frequency', swr: 'SWR', good: 'GOOD', ok: 'OK', poor: 'POOR',
    rl: 'Return loss', z: 'Impedance', bw: 'Bandwidth, SWR up to 2', swept: 'Measured', points: 'points', mhz: 'MHz', ghz: 'GHz', db: 'dB',
    none: 'none', bands: 'Where it works (SWR up to 2)', nowhere: 'Nowhere under SWR 2.', from: 'From', to: 'To',
    width: 'Width', bestIn: 'Best', chart: 'SWR over the sweep', smith: 'Smith chart (dashed: SWR 2)',
    channels: 'Video channels', pick: 'Point at the chart or tap it to read a frequency.',
    pickSmith: 'Point at the trace or tap it. Dot: best frequency. Ring: start of the range. Dashed circle: SWR 2.',
    uncal: 'Not calibrated for this range: the numbers are raw and cannot be trusted. Calibrate on the device.',
    warm: 'The device is warmer or colder than when it was calibrated. Below 2 MHz that costs some accuracy: calibrate again.',
    shot: 'Device screen', all: 'All measured points', freq: 'Frequency, MHz', phase: 'Phase, °',
    files: 'Data files', csv: 'CSV table', s1p: 'Touchstone .s1p', made: 'Made', firmware: 'Firmware', theme: 'Theme', dark: 'Dark', light: 'Light',
  },
  uk: {
    title: 'Звіт по антені', antenna: 'Антена', best: 'Найкраща частота', swr: 'КСХ', good: 'ДОБРЕ', ok: 'НОРМ', poor: 'ПОГАНО',
    rl: 'Зворотні втрати', z: 'Імпеданс', bw: 'Смуга з КСХ до 2', swept: 'Виміряно', points: 'точок', mhz: 'МГц', ghz: 'ГГц', db: 'дБ',
    none: 'немає', bands: 'Де працює (КСХ до 2)', nowhere: 'Ніде немає КСХ до 2.', from: 'Від', to: 'До',
    width: 'Ширина', bestIn: 'Найкраще', chart: 'КСХ по діапазону', smith: 'Діаграма Сміта (пунктир: КСХ 2)',
    channels: 'Відеоканали', pick: 'Наведи на графік або торкни його, щоб прочитати частоту.',
    pickSmith: 'Наведи на лінію або торкни її. Точка: найкраща частота. Кільце: початок діапазону. Пунктир: КСХ 2.',
    uncal: 'Для цього діапазону немає калібрування: цифри сирі, їм не можна вірити. Відкалібруй на приладі.',
    warm: 'Прилад тепліший або холодніший, ніж під час калібрування. Нижче 2 МГц це трохи знижує точність: відкалібруй ще раз.',
    shot: 'Екран приладу', all: 'Усі виміряні точки', freq: 'Частота, МГц', phase: 'Фаза, °',
    files: 'Файли з даними', csv: 'Таблиця CSV', s1p: 'Touchstone .s1p', made: 'Створено', firmware: 'Прошивка', theme: 'Тема', dark: 'Темна', light: 'Світла',
  },
};

/** The reply to `remote data`, or null when it is not one. */
export function parseData(text) {
  const lines = text.split('\n').map((s) => s.trim());
  const i = lines.findIndex((s) => s.startsWith('data '));
  if (i < 0) return null;
  const [start, stop, points, cal] = lines[i].split(' ').slice(1).map(Number);
  if (!(points > 1) || lines[i + 1 + points] !== 'end') throw new Error('the data did not arrive whole');
  return { start, stop, cal: cal === 1, gamma: pairs(lines.slice(i + 1, i + 1 + points)) };
}
function pairs(lines) {
  return lines.map((line) => {
    const [re, im] = line.split(' ').map(Number);
    if (!Number.isFinite(re) || !Number.isFinite(im)) throw new Error('the data arrived damaged');
    return [re, im];
  });
}

/** What was measured: { start, stop, cal, warm, version, gamma: [[re, im]] }, or null when there is no
 *  whole sweep yet. A firmware without `remote data`, and the AetherVNA screens, answer `data`. */
export async function readData(link) {
  const reply = await command(link, 'remote data');
  if (/^no data\r?$/m.test(reply)) return null;
  let data = parseData(reply);
  const cal = await command(link, 'cal');
  if (!data) {
    const [start, stop, points] = (await command(link, 'sweep')).trim().split(/\s+/).map(Number);
    const lines = (await command(link, 'data 0')).trim().split('\n').map((s) => s.trim());
    if (!(points > 1) || lines.length !== points) throw new Error('the data did not arrive whole');
    data = { start, stop, cal: /\bapplied\b/.test(cal), gamma: pairs(lines) };
    if (data.gamma.every(([re, im]) => !re && !im)) return null;       /* nothing measured yet */
  }
  data.warm = /temp moved/.test(cal);
  data.version = (await command(link, 'version')).trim().split(/\s+/)[1] || '';
  return data;
}

export function point(f, [re, im]) {
  const mag = Math.hypot(re, im), d = (1 - re) ** 2 + im * im;
  return {
    f, re, im,
    swr: mag >= 0.999 ? Infinity : (1 + mag) / (1 - mag),
    rl: mag > 1e-5 ? -20 * Math.log10(mag) : 100,
    r: d > 1e-9 ? Z0 * (1 - re * re - im * im) / d : Infinity,
    x: d > 1e-9 ? Z0 * 2 * im / d : Infinity,
    phase: Math.atan2(im, re) * 180 / Math.PI,
  };
}

/** The stretches with SWR up to `limit`, their edges interpolated between the points, as the device does. */
export function stretches(points, limit = 2) {
  const out = [];
  const edge = (i, j) => {                   // inside at i, outside at j
    const a = points[i].swr, b = points[j].swr;
    const t = b === Infinity ? 0 : Math.min(1, Math.max(0, (limit - a) / (b - a)));
    return points[i].f + t * (points[j].f - points[i].f);
  };
  for (let i = 0; i < points.length; i++) {
    if (!(points[i].swr <= limit)) continue;
    const first = i;
    let best = points[i];
    while (i + 1 < points.length && points[i + 1].swr <= limit) { i++; if (points[i].swr < best.swr) best = points[i]; }
    out.push({
      lo: first ? edge(first, first - 1) : points[0].f,
      hi: i + 1 < points.length ? edge(i, i + 1) : points[i].f,
      best: best.f, swr: best.swr,
    });
  }
  return out;
}

function swrAt(points, f) {                  // between two points; null outside the sweep
  if (f < points[0].f || f > points.at(-1).f) return null;
  let k = 0;
  while (k < points.length - 2 && points[k + 1].f < f) k++;
  const a = points[k], b = points[k + 1], t = (f - a.f) / (b.f - a.f);
  if (a.swr === Infinity || b.swr === Infinity) return t < 0.5 ? a.swr : b.swr;
  return a.swr + (b.swr - a.swr) * t;
}

export function analyze(data) {
  const n = data.gamma.length;
  const points = data.gamma.map((g, i) => point(data.start + Math.floor((data.stop - data.start) * i / (n - 1)), g));
  const best = points.reduce((a, p) => (p.rl > a.rl ? p : a));
  const bands = stretches(points);
  const channels = TABLES.map(({ band, rows }) => ({
    band,
    rows: rows.map(([name, ...mhz]) => ({ name, cells: mhz.map((m) => ({ mhz: m, swr: swrAt(points, m * 1e6) })) })),
  })).filter((t) => t.rows.some((r) => r.cells.some((c) => c.swr !== null)));
  return { ...data, points, best, bands, main: bands.find((b) => b.lo <= best.f && best.f <= b.hi), channels };
}

/* ---------- formats ---------- */
const hz = (f, t = TXT.en) => (f >= 1e9 ? `${(f / 1e9).toFixed(3)} ${t.ghz}` : `${(f / 1e6).toFixed(1)} ${t.mhz}`);
const swrText = (s) => (s < 9.995 ? s.toFixed(2) : '>10');
const ohm = (p) => (p.r === Infinity ? '-' : p.r.toFixed(1) + (p.x < 0 ? ' − j' : ' + j') + Math.abs(p.x).toFixed(1) + ' Ω');
const grade = (s) => (s <= 1.5 ? 'good' : s <= 2 ? 'ok' : 'poor');
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

export function toCsv(rep) {
  return 'frequency_hz,s11_re,s11_im,swr,return_loss_db,r_ohm,x_ohm\n' + rep.points.map((p) =>
    [p.f, p.re, p.im, p.swr === Infinity ? 'inf' : p.swr.toFixed(3), p.rl.toFixed(2),
      p.r === Infinity ? 'inf' : p.r.toFixed(2), p.x === Infinity ? 'inf' : p.x.toFixed(2)].join(',')).join('\n') + '\n';
}
export function toS1p(rep, name = '') {
  return `! MafiaVNA64 ${rep.version}, port 1, ${rep.cal ? 'calibrated' : 'NOT calibrated'}\n${name ? `! Antenna: ${name}\n` : ''}# Hz S RI R ${Z0}\n`
    + rep.points.map((p) => `${p.f} ${p.re} ${p.im}`).join('\n') + '\n';
}

/** The name of the saved files, without the extension: the antenna's name, if given, and the time. */
export function fileBase(name, when) {
  const two = (n) => String(n).padStart(2, '0');
  const slug = name.replace(/[\\/:*?"<>|\s\x00-\x1f]+/g, '-').slice(0, 40).replace(/^[-.]+|[-.]+$/g, '');
  return `mafiavna64-${slug || 'report'}-${when.getFullYear()}${two(when.getMonth() + 1)}${two(when.getDate())}-${two(when.getHours())}${two(when.getMinutes())}`;
}

/* ---------- drawings ---------- */
const reading = (p, t) => `${hz(p.f, t)} · ${t.swr} ${swrText(p.swr)} · ${p.rl.toFixed(1)} ${t.db} · ${ohm(p)}`;

function swrChart(rep, lang, width) {
  const t = TXT[lang], h = 240, L = 34, R = 10, T = 8, B = 24, w = width - L - R, ph = h - T - B;
  const max = Math.max(...rep.points.map((p) => p.swr));
  const top = max <= 2 ? 2 : max <= 3 ? 3 : 5;
  const x = (f) => L + (f - rep.start) / (rep.stop - rep.start) * w;
  const y = (s) => T + ph - (Math.min(s, top) - 1) / (top - 1) * ph;
  const n1 = (v) => v.toFixed(1);
  let out = `<svg class="chart" viewBox="0 0 ${width} ${h}" width="${width}" height="${h}" role="img" aria-label="${t.chart}">`;
  for (const s of [1, 1.5, 2, 3, 4, 5]) {
    if (s > top) break;
    out += `<line class="${s === 2 ? 'limit' : 'grid'}" x1="${L}" x2="${L + w}" y1="${n1(y(s))}" y2="${n1(y(s))}"/>`
      + `<text x="${L - 6}" y="${n1(y(s) + 4)}" text-anchor="end">${s}</text>`;
  }
  const ghz = rep.stop > 1e9, ticks = width < 420 ? 2 : 4;
  for (let i = 0; i <= ticks; i++) {
    const f = rep.start + (rep.stop - rep.start) * i / ticks;
    out += `<text x="${n1(x(f))}" y="${h - 6}" text-anchor="${i === 0 ? 'start' : i === ticks ? 'end' : 'middle'}">`
      + `${ghz ? (f / 1e9).toFixed(2) : Math.round(f / 1e6)}${i === ticks ? ' ' + (ghz ? t.ghz : t.mhz) : ''}</text>`;
  }
  for (const b of rep.bands) out += `<rect class="works" x="${n1(x(b.lo))}" y="${T + ph - 4}" width="${n1(Math.max(2, x(b.hi) - x(b.lo)))}" height="4"/>`;
  out += `<polyline class="trace" points="${rep.points.map((p) => n1(x(p.f)) + ',' + n1(y(p.swr))).join(' ')}"/>`;
  if (rep.best.swr <= top) out += `<circle class="best" cx="${n1(x(rep.best.f))}" cy="${n1(y(rep.best.swr))}" r="4.5"/>`;
  out += `<line class="cross" x1="0" x2="0" y1="${T}" y2="${T + ph}"/></svg>`;
  const marks = rep.points.map((p) => [Math.round(x(p.f) * 10) / 10, reading(p, t)]);
  return `<div class="plot" data-marks="${esc(JSON.stringify(marks))}">${out}<p class="read">${t.pick}</p></div>`;
}

/* The readout of the charts. It runs on the page and, as text, inside the exported file.
 * A mark is [x, text] on a chart over frequency (the cursor is a line) and [x, text, y] on the Smith chart. */
export function hover(root) {
  for (const plot of root.querySelectorAll('.plot')) {
    const marks = JSON.parse(plot.dataset.marks), svg = plot.querySelector('svg'), cursor = plot.querySelector('.cross');
    const show = (e) => {
      const box = svg.getBoundingClientRect(), k = svg.viewBox.baseVal.width / box.width;
      const x = (e.clientX - box.left) * k, y = (e.clientY - box.top) * k;
      const far = (m) => Math.hypot(m[0] - x, m.length > 2 ? m[2] - y : 0);
      const m = marks.reduce((a, b) => (far(b) < far(a) ? b : a));
      if (m.length > 2) { cursor.setAttribute('cx', m[0]); cursor.setAttribute('cy', m[2]); }
      else { cursor.setAttribute('x1', m[0]); cursor.setAttribute('x2', m[0]); }
      cursor.style.opacity = 1;
      plot.querySelector('.read').textContent = m[1];
    };
    svg.addEventListener('pointermove', show); svg.addEventListener('pointerdown', show);
  }
}

function smithChart(rep, lang) {
  const t = TXT[lang], C = 360, K = 340, X = (re) => (C + re * K).toFixed(1), Y = (im) => (C - im * K).toFixed(1);
  const circle = (re, im, r, cls) => `<circle class="${cls}" cx="${X(re)}" cy="${Y(im)}" r="${(r * K).toFixed(1)}"/>`;
  const label = (re, im, anchor, text) => `<text x="${X(re)}" y="${Y(im)}" text-anchor="${anchor}" dominant-baseline="middle">${text}</text>`;
  const lines = [0.2, 0.5, 1, 2, 5];
  let out = `<svg class="smith" viewBox="0 0 720 720" role="img" aria-label="${t.smith}">`
    + `<clipPath id="unit">${circle(0, 0, 1, '')}</clipPath><g clip-path="url(#unit)">`;
  for (const r of lines) out += circle(r / (1 + r), 0, 1 / (1 + r), 'grid');
  for (const x of lines) out += circle(1, 1 / x, 1 / x, 'grid') + circle(1, -1 / x, 1 / x, 'grid');
  out += `<line class="grid" x1="${X(-1)}" x2="${X(1)}" y1="${C}" y2="${C}"/></g>`;
  /* ohms (50 ohm system): resistance along the middle, reactance round the rim */
  for (const r of lines) out += label((r - 1) / (r + 1) + 0.012, 0.065, 'start', r * 50);
  for (const x of lines) {
    const re = (x * x - 1) / (x * x + 1), im = 2 * x / (x * x + 1);
    const anchor = re < -0.3 ? 'start' : re > 0.3 ? 'end' : 'middle';
    out += label(re * 0.92, im * 0.92, anchor, `+j${x * 50}`) + label(re * 0.92, -im * 0.92, anchor, `-j${x * 50}`);
  }
  out += circle(0, 0, 1, 'rim') + circle(0, 0, 1 / 3, 'limit')
    + `<polyline class="trace" points="${rep.points.map((p) => X(p.re) + ',' + Y(p.im)).join(' ')}"/>`
    + `<circle class="start" cx="${X(rep.points[0].re)}" cy="${Y(rep.points[0].im)}" r="6"/>`
    + circle(rep.best.re, rep.best.im, 8 / K, 'best')
    + '<circle class="cross" r="12"/></svg>';
  const marks = rep.points.map((p) => [Number(X(p.re)), reading(p, t), Number(Y(p.im))]);
  return `<div class="plot" data-marks="${esc(JSON.stringify(marks))}">${out}<p class="read">${t.pickSmith}</p></div>`;
}

/* ---------- the report ---------- */
/** The part that the page shows and the file holds. width: of the SWR chart, px. */
export function reportBody(rep, lang, width) {
  const t = TXT[lang], b = rep.best, g = grade(b.swr);
  const tile = (name, value) => `<div><dt>${name}</dt><dd>${value}</dd></div>`;
  let out = '';
  if (!rep.cal) out += `<p class="alert poor">${t.uncal}</p>`;
  else if (rep.warm && rep.start < 2e6) out += `<p class="alert ok">${t.warm}</p>`;
  out += `<div class="hero-r ${g}"><span>${t.best}</span><strong>${hz(b.f, t)}</strong>`
    + `<em>${t.swr} ${swrText(b.swr)} · ${t[g]}</em></div>`
    + `<dl class="tiles">${tile(t.rl, `${b.rl.toFixed(1)} ${t.db}`)}${tile(t.z, ohm(b))}`
    + tile(t.bw, rep.main ? hz(rep.main.hi - rep.main.lo, t) : t.none)
    + `${tile(t.swept, `${hz(rep.start, t)} – ${hz(rep.stop, t)}<br>${t.points}: ${rep.points.length}`)}</dl>`
    + `<h3>${t.chart}</h3>${swrChart(rep, lang, width)}<h3>${t.bands}</h3>`;
  out += rep.bands.length
    ? `<div class="scroll"><table><tr><th>${t.from}</th><th>${t.to}</th><th>${t.width}</th><th>${t.bestIn}</th><th>${t.swr}</th></tr>`
      + rep.bands.map((s) => `<tr><td>${hz(s.lo, t)}</td><td>${hz(s.hi, t)}</td><td>${hz(s.hi - s.lo, t)}</td><td>${hz(s.best, t)}</td>`
        + `<td class="${grade(s.swr)}">${swrText(s.swr)}</td></tr>`).join('') + '</table></div>'
    : `<p>${t.nowhere}</p>`;
  for (const table of rep.channels) {
    const low = Math.min(...table.rows.flatMap((r) => r.cells.map((c) => c.swr ?? Infinity)));
    out += `<h3>${t.channels} ${table.band} ${t.ghz} · ${t.swr}</h3><div class="scroll"><table class="channels"><tr><th></th>`
      + [1, 2, 3, 4, 5, 6, 7, 8].map((n) => `<th>${n}</th>`).join('') + '</tr>'
      + table.rows.map((r) => `<tr><th>${r.name}</th>` + r.cells.map((c) => (c.swr === null ? '<td>-</td>'
        : `<td class="${grade(c.swr)}${c.swr === low ? ' top' : ''}"><small>${c.mhz}</small>${c.swr < 9.95 ? c.swr.toFixed(1) : '>10'}</td>`)).join('') + '</tr>').join('')
      + '</table></div>';
  }
  return out + `<h3>${t.smith}</h3>${smithChart(rep, lang)}`;
}

/** Rules for reportBody(), for both the page and the file: the colours are the custom properties. */
export const REPORT_CSS = `
.rep h3 { font-size:.95rem; font-weight:600; color:var(--muted); margin:22px 0 8px; }
.rep .alert { border:1px solid currentColor; border-radius:8px; padding:10px 12px; margin:0 0 14px; font-size:.9rem; }
.rep .good { color:var(--good); } .rep .ok { color:var(--mid); } .rep .poor { color:var(--bad); }
.rep .hero-r { display:flex; flex-wrap:wrap; align-items:baseline; gap:4px 16px; }
.rep .hero-r span { flex-basis:100%; color:var(--muted); font-size:.85rem; }
.rep .hero-r strong { color:var(--text); font-size:2.4rem; line-height:1.1; }
.rep .hero-r em { font-style:normal; font-weight:700; font-size:1.2rem; }
.rep .tiles { display:grid; grid-template-columns:repeat(auto-fit, minmax(150px, 1fr)); gap:10px; margin:14px 0 0; }
.rep .tiles div { border:1px solid var(--line); border-radius:8px; padding:8px 12px; }
.rep dt { color:var(--muted); font-size:.8rem; } .rep dd { margin:2px 0 0; font-weight:600; }
.rep .scroll { overflow-x:auto; }
.rep table { border-collapse:collapse; width:100%; font-size:.85rem; font-variant-numeric:tabular-nums; }
.rep th, .rep td { border-bottom:1px solid var(--line); padding:5px 6px; text-align:right; white-space:nowrap; }
.rep th { color:var(--muted); font-weight:600; }
.rep .channels th, .rep .channels td { text-align:center; padding:4px 3px; }
.rep .channels small { display:block; color:var(--muted); font-size:.7rem; }
.rep .channels td.top { font-weight:700; box-shadow:inset 0 0 0 2px var(--text); }
.rep svg { display:block; max-width:100%; }
.rep .chart { touch-action:pan-y; height:auto; }
.rep .smith { width:min(100%, 82vh); height:auto; margin:0 auto; touch-action:pan-y; }
.rep .smith * { vector-effect:non-scaling-stroke; }
.rep .smith text { font-size:15px; }
.rep svg.smith .grid { stroke:color-mix(in srgb, var(--muted) 34%, transparent); }
@media (max-width:560px) { .rep .smith text { font-size:24px; } }
.rep text { fill:var(--muted); font-size:12px; }
.rep .grid { stroke:var(--line); stroke-width:1; fill:none; }
.rep .rim { stroke:var(--muted); stroke-width:1; fill:none; }
.rep .limit { stroke:var(--good); stroke-width:1.5; stroke-dasharray:6 4; fill:none; }
.rep .trace { stroke:var(--trace); stroke-width:2; fill:none; stroke-linejoin:round; }
.rep .works { fill:var(--good); }
.rep .best { fill:var(--text); stroke:var(--card); stroke-width:2; }
.rep .start { fill:var(--card); stroke:var(--trace); stroke-width:2; }
.rep .cross { stroke:var(--muted); stroke-width:1; opacity:0; }
.rep circle.cross { stroke:var(--text); stroke-width:2; fill:none; }
.rep .read { min-height:1.5em; margin:4px 0 0; color:var(--muted); font-size:.85rem; font-variant-numeric:tabular-nums; }`;

/* The colours of the file: dark as the page, light by the switch and always on paper. */
const DARK = 'color-scheme:dark; --bg:#0d0d0d; --card:#0d0d0d; --line:#2a2a2a; --text:#eee; --muted:#9a9a9a; --good:#3ddc84; --mid:#ffd000; --bad:#ff6b5e; --trace:#ffd000;';
const LIGHT = 'color-scheme:light; --bg:#fff; --card:#fff; --line:#dcdcd8; --text:#111; --muted:#62625e; --good:#0f7a3d; --mid:#8a5a00; --bad:#b3261e; --trace:#2a5fb0;';

/* The switch inside the exported file; it runs there as text. */
function themes(doc) {
  const buttons = doc.querySelectorAll('[data-theme]');
  for (const b of buttons) b.addEventListener('click', () => {
    doc.documentElement.classList.toggle('light', b.dataset.theme === 'light');
    for (const o of buttons) o.setAttribute('aria-pressed', String(o === b));
  });
}

/** The whole report as one HTML file: the screen of the device, every point, and the data files inside it. */
export function reportDocument(rep, lang, shot, when, name = '') {
  const t = TXT[lang], base = fileBase(name, when);
  const file = (name, type, text, label) => `<a download="${name}" href="data:${type};charset=utf-8,${encodeURIComponent(text)}">${label}</a>`;
  const rows = rep.points.map((p) => `<tr><td>${(p.f / 1e6).toFixed(3)}</td><td>${swrText(p.swr)}</td><td>${p.rl.toFixed(2)}</td>`
    + `<td>${p.r === Infinity ? '-' : p.r.toFixed(2)}</td><td>${p.x === Infinity ? '-' : p.x.toFixed(2)}</td>`
    + `<td>${Math.hypot(p.re, p.im).toFixed(4)}</td><td>${p.phase.toFixed(1)}</td></tr>`).join('');
  return `<!doctype html>
<html lang="${lang}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>${name ? esc(name) : `MafiaVNA64 · ${t.title}`} · ${hz(rep.best.f, t)}</title>
<style>
:root { ${DARK} }
:root.light { ${LIGHT} }
body { margin:0; background:var(--bg); color:var(--text); font:15px/1.5 system-ui, -apple-system, "Segoe UI", sans-serif; -webkit-print-color-adjust:exact; print-color-adjust:exact; }
main { max-width:760px; margin:0 auto; padding:24px 16px 48px; }
header { display:flex; flex-wrap:wrap; align-items:center; gap:10px; } h1 { flex:1; font-size:1.4rem; margin:0; }
.theme { display:flex; border:1px solid var(--line); border-radius:8px; overflow:hidden; }
.theme button { font:inherit; font-size:.85rem; font-weight:600; border:0; padding:6px 12px; background:transparent; color:var(--muted); cursor:pointer; }
.theme button[aria-pressed="true"] { background:var(--text); color:var(--bg); }
.name { font-size:1.15rem; margin:8px 0 0; overflow-wrap:anywhere; }
.meta { color:var(--muted); margin:4px 0 18px; font-size:.9rem; }
.device { text-align:center; } figure { margin:0; } figure img { display:block; width:320px; max-width:100%; height:auto; margin:0 auto; border:1px solid var(--line); }
a { color:var(--trace); margin-right:18px; }
details { margin-top:22px; border:1px solid var(--line); border-radius:8px; }
summary { display:flex; align-items:center; gap:10px; padding:12px 14px; border-radius:8px; cursor:pointer; font-weight:600; list-style:none; user-select:none; }
summary::-webkit-details-marker { display:none; }
summary:hover { background:color-mix(in srgb, var(--text) 7%, transparent); }
summary b { border:1px solid var(--line); border-radius:999px; padding:0 9px; color:var(--muted); font-size:.8rem; font-weight:600; }
summary::after { content:""; width:7px; height:7px; margin:0 4px 4px auto; border:solid var(--muted); border-width:0 2px 2px 0; transform:rotate(45deg); }
details[open] summary { border-bottom:1px solid var(--line); border-radius:8px 8px 0 0; }
details[open] summary::after { margin-bottom:-4px; transform:rotate(-135deg); }
details .scroll { padding:0 8px 4px; }
details tr:last-child td { border-bottom:0; }
@media (max-width:560px) { .rep .chart text { font-size:22px; } }    /* the file's chart is 720 wide and shrinks */
@media print { :root, :root.light { ${LIGHT} } .theme, .files, .read { display:none; } h3 { break-after:avoid; } figure, svg, tr { break-inside:avoid; } }
${REPORT_CSS}
</style></head><body><main class="rep">
<header><h1>MafiaVNA64 · ${t.title}</h1>
<div class="theme" role="group" aria-label="${t.theme}"><button type="button" data-theme="dark" aria-pressed="true">${t.dark}</button><button type="button" data-theme="light" aria-pressed="false">${t.light}</button></div></header>
${name ? `<p class="name">${t.antenna}: <strong>${esc(name)}</strong></p>\n` : ''}<p class="meta">${t.made}: ${esc(when.toLocaleString(lang))} · ${t.firmware}: ${esc(rep.version)}</p>
${reportBody(rep, lang, 720)}
<section class="device"><h3>${t.shot}</h3><figure><img alt="${t.shot}" src="${shot}"></figure></section>
<div class="files"><h3>${t.files}</h3>${file(`${esc(base)}.csv`, 'text/csv', toCsv(rep), t.csv)}${file(`${esc(base)}.s1p`, 'text/plain', toS1p(rep, name), t.s1p)}</div>
<details open><summary>${t.all} <b>${rep.points.length}</b></summary><div class="scroll"><table>
<tr><th>${t.freq}</th><th>${t.swr}</th><th>${t.rl}, ${t.db}</th><th>R, Ω</th><th>X, Ω</th><th>|Γ|</th><th>${t.phase}</th></tr>${rows}</table></div></details>
</main><script>(${hover.toString()})(document);
(${themes.toString()})(document);</script></body></html>
`;
}
