// Tests of flasher.js against a mock of the V2 bootloader (no device needed): node web/test.mjs [image.bin]
// The mock parses the command stream the way the open V2 bootloader does and keeps the "flash" it is given.
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { Link, probe, serialNumber, flash, checkImage, encodeChunk, APP_ADDR, APP_END } from './flasher.js';
import { command, hello, decodeCapture, toImage, tapPoint } from './remote.js';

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
console.log('ALL PASSED');
