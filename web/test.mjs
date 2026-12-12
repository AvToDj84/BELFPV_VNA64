// Tests of flasher.js against a mock of the V2 bootloader (no device needed): node web/test.mjs [image.bin]
// The mock parses the command stream the way the open V2 bootloader does and keeps the "flash" it is given.
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { Link, probe, serialNumber, flash, checkImage, encodeChunk, APP_ADDR, APP_END } from './flasher.js';
import { command, hello, screen, shot, decodeCapture, toImage, tapPoint } from './remote.js';
import { parseData, readData, analyze, stretches, toCsv, toS1p, reportBody, reportDocument, fileBase } from './report.js';

class MockBootloader {
  constructor({ major = 0xff, silentAfter = Infinity } = {}) {
    this.regs = new Uint8Array(256);
    this.regs.set([2, 1, 0, major, 0], 0xf0);
    this.regs.set([0x78, 0x56, 0x34, 0x12, 0xbc, 0x9a, 0x78, 0x56, 0xf0, 0xde, 0xbc, 0x9a], 0xd0);
    this.flash = new Map();           // address -> byte
    this.start = 0; this.reset = false; this.state = []; this.in = []; this.fifoBytes = 0;
    this.silentAfter = silentAfter; this.stream = createHash('sha256');
    let ctrl;
    this.readable = new ReadableStream({ start: (c) => { ctrl = c; } });
    this.out = (bytes) => ctrl.enqueue(Uint8Array.from(bytes));
    this.writable = new WritableStream({ write: (chunk) => this.feed(chunk) });
  }
  async open() {} async close() {}
  feed(chunk) {
    this.stream.update(chunk);
    for (const b of chunk) this.step(b);
  }
  step(b) {
    const s = this.state;
    if (!s.length) {                                   // a new command
      if (b === 0x00) return;
      if (b === 0x0d) { if (this.fifoBytes < this.silentAfter) this.out([0x32]); return; }
      s.push(b); return;
    }
    s.push(b);
    const op = s[0];
    const lens = { 0x10: 2, 0x12: 2, 0x20: 3, 0x22: 6 };
    if (op !== 0x28 && !(op in lens)) throw new Error('unknown command 0x' + op.toString(16));
    const total = op === 0x28 ? (s.length < 3 ? Infinity : 3 + s[2]) : lens[op];
    if (s.length < total) return;
    if (op === 0x10) this.out([this.regs[s[1]]]);
    else if (op === 0x12) this.out(this.regs.slice(s[1], s[1] + 4));
    else if (op === 0x20) { if (s[1] === 0xef && s[2] === 0x5e) this.reset = true; }
    else if (op === 0x22) { if (s[1] === 0xe0) this.start = (s[2] | s[3] << 8 | s[4] << 16 | s[5] << 24) >>> 0; }
    else if (op === 0x28) { for (const x of s.slice(3)) { this.flash.set(this.start++, x); this.fifoBytes++; } }
    this.state = [];
  }
}

const image = readFileSync(process.argv[2] ?? new URL('../fw/mafiavna64.bin', import.meta.url));
const bytes = new Uint8Array(image.buffer, image.byteOffset, image.byteLength);

// 1. the probe reads the bootloader's identity and the serial number
{
  const dev = new MockBootloader(); const link = new Link(dev); await link.open();
  const p = await probe(link);
  assert.deepEqual(p, { variant: 2, protocol: 1, hardware: 0, major: 0xff, minor: 0, bootloader: true });
  assert.equal(await serialNumber(link), '12345678-56789abc-9abcdef0');
  await link.close();
}
// 2. a device running a firmware (major version != 0xFF) is not taken for a bootloader
{
  const dev = new MockBootloader({ major: 1 }); const link = new Link(dev); await link.open();
  assert.equal((await probe(link)).bootloader, false);
  await link.close();
}
// 3. flashing: the flash holds the image from 0x08004000, nothing below it, and the device is reset
{
  const dev = new MockBootloader(); const link = new Link(dev); await link.open();
  const img = checkImage(bytes);
  const marks = []; await flash(link, img, (d, t) => marks.push([d, t]));
  assert.equal(dev.reset, true);
  assert.equal(dev.flash.size, img.length);
  assert.ok([...dev.flash.keys()].every((a) => a >= APP_ADDR && a < APP_END));
  for (let i = 0; i < img.length; i++) if (dev.flash.get(APP_ADDR + i) !== img[i]) assert.fail('byte ' + i + ' differs');
  assert.deepEqual(marks.at(-1), [img.length, img.length]);
  await link.close();
  console.log('stream sha256', dev.stream.digest('hex'));
}
// 4. a device that stops answering makes flash() fail instead of hanging
{
  const dev = new MockBootloader({ silentAfter: 5000 }); const link = new Link(dev); await link.open();
  await assert.rejects(flash(link, checkImage(bytes)), /stopped answering/);
  await link.close();
}
// 5. the file checks
{
  assert.throws(() => checkImage(new Uint8Array(100)), /too small/);
  assert.throws(() => checkImage(new Uint8Array(APP_END - APP_ADDR + 4)), /most this device/);
  const bad = bytes.slice(); new DataView(bad.buffer).setUint32(0, 0x08004000, true);
  assert.throws(() => checkImage(bad), /stack/);
  const bad2 = bytes.slice(); new DataView(bad2.buffer).setUint32(4, 0x08000101, true);
  assert.throws(() => checkImage(bad2), /reset vector/);
  const odd = checkImage(bytes.slice(0, bytes.length - 1));
  assert.equal(odd.length % 4, 0); assert.equal(odd.at(-1), 0xff);
  assert.equal(encodeChunk(new Uint8Array(300)).length, 3 + 255 + 3 + 45 + 1);
}
// 6. the pages: every id is unique (a repeated id once made the Flash handler fire from the wrong element),
//    what a page refers to exists, and every text key is there in both languages
for (const page of ['index.html', 'remote.html']) {
  const html = readFileSync(new URL('./' + page, import.meta.url), 'utf8');
  const ids = [...html.matchAll(/\bid="([^"]+)"/g)].map((m) => m[1]);
  const dup = [...new Set(ids.filter((i, n) => ids.indexOf(i) !== n))];
  assert.deepEqual(dup, [], page + ': duplicate id: ' + dup);
  for (const m of html.matchAll(/\$\('([\w-]+)'\)/g)) assert.ok(ids.includes(m[1]), page + ': script uses a missing id: ' + m[1]);
  for (const m of html.matchAll(/href="#([\w-]+)"/g)) assert.ok(ids.includes(m[1]), page + ': anchor without a target: ' + m[1]);
  for (const m of html.matchAll(/(?:href="|src="|from ')(?:\.\/)?([\w-]+\.(?:html|css|js|svg|png))[#"']/g)) {
    assert.ok(existsSync(new URL('./' + m[1], import.meta.url)), page + ': missing file: ' + m[1]);
  }
  for (const m of html.matchAll(/data-(?:t|alt|label|title)="(\w+)"/g)) {
    const n = [...html.matchAll(new RegExp('\\b' + m[1] + ': [\'"]', 'g'))].length;
    assert.equal(n, 2, page + ': text key in ' + n + ' languages: ' + m[1]);
  }
}
// 7. screen and control: the console of a running device
class MockConsole {
  constructor(replies) {
    this.sent = []; let line = '', ctrl;
    this.readable = new ReadableStream({ start: (c) => { ctrl = c; } });
    this.writable = new WritableStream({ write: (chunk) => {
      for (const b of chunk) {
        if (b !== 13) { line += String.fromCharCode(b); continue; }
        if (!line) continue;
        this.sent.push(line);
        const r = replies(line); line = '';
        if (r !== null) for (let i = 0; i < r.length + 4; i += 7) ctrl.enqueue(new TextEncoder().encode((r + 'ch> ').slice(i, i + 7)));   /* split as USB does */
      }
    } });
  }
  async open() {} async close() {}
}
{
  const tail = '0000*1280 \r\nE\r\nend\r\nch> ';   /* the rest of a picture whose port was closed */
  const answers = [['remote 1\r\n', 'ok'], ['remote?\r\n', 'old'], [null, 'silent'], [tail + 'remote 1\r\n', 'ok']];
  for (const [reply, want] of answers) {
    const link = new Link(new MockConsole(() => reply)); await link.open();
    assert.equal(await hello(link, 300), want);
    await link.close();
  }
  // a capture: a red window of 2x2 at (1, 0), one green pixel at the panel's last corner
  const text = 'capture 480 320 rot\r\nW 1 0 2 1\r\nf800*3 f800*1 \r\nE\r\nW 479 319 479 319\r\n07e0*1 \r\nE\r\nend\r\n';
  const link = new Link(new MockConsole((l) => (l === 'lcd capture' ? text : ''))); await link.open();
  const frame = decodeCapture(await command(link, 'lcd capture'));
  await link.close();
  const img = toImage(frame);
  assert.deepEqual([img.width, img.height, frame.rotated], [320, 480, true]);
  const at = (x, y) => [...img.data.slice((y * 320 + x) * 4, (y * 320 + x) * 4 + 3)];
  assert.deepEqual(at(319, 1), [255, 0, 0]);       // panel (1, 0): top right of the portrait screen
  assert.deepEqual(at(318, 2), [255, 0, 0]);       // panel (2, 1)
  assert.deepEqual(at(0, 479), [0, 255, 0]);       // panel (479, 319): bottom left
  assert.deepEqual(at(0, 0), [0, 0, 0]);
  assert.deepEqual(tapPoint(frame, 319, 1), [1, 0]);
  assert.deepEqual(tapPoint({ rotated: false }, 5, 6), [5, 6]);
  assert.throws(() => decodeCapture('capture 480 320\r\nW 0 0 0 0\r\n0000*2 \r\nE\r\nend\r\n'), /damaged/);
  assert.throws(() => decodeCapture('capture 480 320\r\nW 0 0 0 0\r\n0000*1 \r\n'), /whole/);
  assert.throws(() => decodeCapture('error: the screen is off\r\n'), /no picture/);
}
// 8. the packed picture, and "same" while nothing changed
{
  // 40 colours, so that the 32 the palette holds wrap around
  const many = Array.from({ length: 40 }, (_, i) => '#' + (i + 1).toString(16).padStart(4, '0')).join('');
  const f = decodeCapture('screen 7 rot\r\nW 0 0 49 0\r\n' + many + '\r\n@H3#f8002\r\n@2H\r\nE\r\nend\r\n');
  assert.deepEqual([f.gen, f.rotated], [7, true]);
  assert.deepEqual([...f.pixels.slice(38, 50)], [39, 40, 33, 9, 9, 9, 0xf800, 0xf800, 33, 33, 0xf800, 0]);
  assert.throws(() => decodeCapture('screen 1\r\nW 0 0 0 0\r\n@\r\nE\r\nend\r\n'), /damaged/);   /* a colour never sent */
  assert.throws(() => decodeCapture('screen 1\r\nW 0 0 0 0\r\n#00002\r\nE\r\nend\r\n'), /damaged/);
  const replies = { 'remote screen': 'screen 3\r\nW 0 0 0 0\r\n#ffff\r\nE\r\nend\r\n', 'remote screen 3': 'same\r\n' };
  const link = new Link(new MockConsole((l) => replies[l] ?? 'remote 1\r\n')); await link.open();
  assert.equal((await screen(link)).gen, 3);
  assert.equal(await screen(link, 3), null);
  assert.equal(await screen(link, 4), 'old');      /* what an older firmware says to any `remote ...` */
  assert.equal(await shot(link), 'old');
  replies['remote shot'] = replies['remote screen'];
  assert.equal((await shot(link)).pixels[0], 0xffff);
  await link.close();
}
// 9. the report
{
  // a series resonance: 55 ohm at 5.8 GHz
  const f0 = 5.8e9, start = 4.9e9, stop = 6.3e9, n = 201;
  const gamma = Array.from({ length: n }, (_, i) => {
    const f = start + (stop - start) * i / (n - 1), R = 55, x = 500 * (f / f0 - f0 / f), d = (R + 50) ** 2 + x * x;
    return [((R - 50) * (R + 50) + x * x) / d, x * (R + 50 - (R - 50)) / d];
  });
  const sent = `data ${start} ${stop} ${n} 1\r\n` + gamma.map(([a, b]) => a.toFixed(5) + ' ' + b.toFixed(5)).join('\r\n') + '\r\nend\r\n';
  assert.equal(parseData(sent).gamma.length, n);
  assert.throws(() => parseData(sent.slice(0, -20)), /whole/);
  const rep = analyze({ ...parseData(sent), version: 'v<1>', warm: false });
  assert.ok(Math.abs(rep.best.f - f0) <= 7e6 && Math.abs(rep.best.swr - 1.1) < 0.01);
  assert.ok(Math.abs(rep.best.r - 55) < 0.5 && Math.abs(rep.best.x) < 4);
  assert.equal(rep.bands.length, 1);
  assert.ok(rep.main.lo < f0 && rep.main.hi > f0 && Math.abs(stretches(rep.points, 2)[0].lo - rep.main.lo) < 1);
  assert.equal(rep.channels.length, 1);            /* 1.2 GHz is outside the sweep */
  assert.equal(rep.channels[0].rows[3].cells[3].mhz, 5800);
  assert.ok(Math.abs(rep.channels[0].rows[3].cells[3].swr - 1.1) < 0.02);
  assert.equal(toCsv(rep).trim().split('\n').length, n + 1);
  assert.match(toS1p(rep), /# Hz S RI R 50\n4900000000 /);
  const at = new Date(2026, 11, 12, 17, 5);
  assert.equal(fileBase('', at), 'mafiavna64-report-20261212-1705');
  assert.equal(fileBase('Lolli / pop: №2', at), 'mafiavna64-Lolli-pop-№2-20261212-1705');
  const named = reportDocument(rep, 'uk', 'data:image/png;base64,AAAA', at, '<b>x</b>');
  assert.ok(named.includes('Антена: <strong>&lt;b') && !named.includes('<b>x</b>'));      /* the name is text, never markup */
  assert.match(toS1p(rep, 'Lolli'), /! Antenna: Lolli\n# Hz S RI/);
  for (const lang of ['en', 'uk']) {
    const doc = reportDocument(rep, lang, 'data:image/png;base64,AAAA', at);
    assert.ok(doc.includes('data:image/png;base64,AAAA') && doc.includes('mafiavna64-report-20261212-1705.s1p') && doc.includes('v&lt;1&gt;'));
    assert.ok(!/undefined|NaN/.test(doc.replace(/<script>[\s\S]*<\/script>/, '')), 'a hole in the report');
  }
  assert.ok(!reportBody(rep, 'en', 400).includes('alert'));
  assert.ok(!reportBody({ ...rep, warm: true }, 'en', 400).includes('alert'));              /* 4.9 GHz: the drift is a low band matter */
  assert.ok(reportBody({ ...rep, warm: true, start: 50000 }, 'en', 400).includes('alert ok'));
  assert.ok(reportBody({ ...rep, cal: false }, 'en', 400).includes('alert poor'));
  // nothing connected to the port: total reflection everywhere
  const open = analyze({ start, stop, cal: true, warm: true, version: '', gamma: gamma.map(() => [1, 0]) });
  assert.equal(open.bands.length, 0);
  assert.ok(!/undefined|NaN/.test(reportBody(open, 'uk', 400)));
  // an older firmware answers "remote 1": the NanoVNA commands then, and no data before the first sweep
  const replies = { 'remote data': 'remote 1\r\n', cal: 'open short load applied temp moved: recalibrate\r\n', sweep: '1000000 2000000 3\r\n',
    'data 0': '1.000000000e-01 0.000000000e+00\r\n'.repeat(3), version: 'MafiaVNA64 v0.4.0 Dec 1 2026\r\n' };
  const link = new Link(new MockConsole((l) => replies[l])); await link.open();
  const old = await readData(link);
  assert.deepEqual([old.cal, old.warm, old.version, old.gamma.length, old.gamma[0][0]], [true, true, 'v0.4.0', 3, 0.1]);
  replies['data 0'] = '0.000000000 0.000000000\r\n'.repeat(3);
  assert.equal(await readData(link), null);
  replies['remote data'] = 'no data\r\n';
  assert.equal(await readData(link), null);
  await link.close();
}
console.log('ALL PASSED');
