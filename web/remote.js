// Screen and control of a running MafiaVNA64 over its USB console (Web Serial).
// `lcd capture` redraws the screen and sends what it drew; `ui tap` and `ui jog` stand in for the touch
// screen and the jog. The serial port is wrapped in the Link of flasher.js.
// SPDX-License-Identifier: GPL-3.0-or-later

const W = 480, H = 320;                  // the panel; the DipStick screens are portrait on it
const PROMPT = 'ch> ';

/** Wait for more input on the link. false: nothing came within ms. */
function more(link, ms) {
  return new Promise((resolve) => {
    const timer = setTimeout(() => resolve(false), ms);
    link.waiters.push(() => { clearTimeout(timer); resolve(true); });
  });
}

/** Send one console line and return what the device printed before its next prompt. `done` can ask for
 *  more than a prompt. Throws when the port closes or the device is silent for idleMs. */
export async function command(link, line, idleMs = 10000, done = (text) => text.endsWith(PROMPT)) {
  link.flushInput();
  await link.write(new TextEncoder().encode(line + '\r'));
  const decoder = new TextDecoder();
  let text = '';
  for (;;) {
    if (link.buf.length) { text += decoder.decode(link.buf, { stream: true }); link.flushInput(); }
    if (done(text)) return text.slice(0, -PROMPT.length);
    if (link.closed) throw new Error('disconnected');
    if (!await more(link, idleMs)) throw new Error('no answer');
  }
}

/** Is this a firmware that can be controlled? 'ok', 'old' (a console without `remote`) or 'silent'
 *  (no console: update mode, or another firmware). Nothing sent here means anything to the bootloader.
 *  Only the answer to `remote` counts: a port closed in the middle of a picture leaves the rest of it,
 *  and its prompt, in the device for the next one who opens. */
export async function hello(link, ms = 2000) {
  await link.write(Uint8Array.of(13));               // ends a half-received line
  await new Promise((r) => setTimeout(r, 200));
  const answer = /remote( 1|\?)\r\n$/;               // "remote 1", or "remote?" from a firmware without it
  try {
    const text = await command(link, 'remote', ms, (s) => s.endsWith(PROMPT) && answer.test(s.slice(-16, -PROMPT.length)));
    return text.endsWith('remote 1\r\n') ? 'ok' : 'old';
  } catch { return 'silent'; }
}

/** The reply to `lcd capture`: each window as "W x0 y0 x1 y1", its pixels as "cccc*n" runs (RGB565
 *  hex, count), "E"; "end" closes the picture. rotated: a portrait screen. */
export function decodeCapture(text) {
  const lines = text.split('\n').map((s) => s.trim());
  let i = lines.findIndex((s) => s.startsWith('capture '));
  if (i < 0) throw new Error('the device sent no picture');
  const rotated = lines[i].endsWith(' rot');
  const pixels = new Uint16Array(W * H);
  let win = null, pos = 0;
  for (i++; i < lines.length; i++) {
    const line = lines[i];
    if (line === 'end') return { pixels, rotated };
    if (line === 'E') win = null;
    else if (line.startsWith('W ')) {
      const [x0, y0, x1, y1] = line.slice(2).split(' ').map(Number);
      if (!(x0 >= 0 && y0 >= 0 && x1 >= x0 && y1 >= y0 && x1 < W && y1 < H)) throw new Error('a bad window in the picture');
      win = { x0, y0, w: x1 - x0 + 1, size: (x1 - x0 + 1) * (y1 - y0 + 1) }; pos = 0;
    } else if (win && line) {
      for (const run of line.split(' ')) {
        const [hex, count] = run.split('*');
        const color = parseInt(hex, 16);
        let n = Number(count);
        if (!(n > 0) || pos + n > win.size) throw new Error('the picture arrived damaged');
        for (; n > 0; n--, pos++) pixels[(win.y0 + (pos / win.w | 0)) * W + win.x0 + pos % win.w] = color;
      }
    }
  }
  throw new Error('the picture did not arrive whole');
}

/** RGBA pixels as the person holding the device sees them: 320x480 for a portrait screen. */
export function toImage({ pixels, rotated }) {
  const width = rotated ? H : W, height = rotated ? W : H;
  const data = new Uint8ClampedArray(width * height * 4);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const [lx, ly] = tapPoint({ rotated }, x, y);
      const c = pixels[ly * W + lx], o = (y * width + x) * 4;
      data[o] = (c >> 11) * 255 / 31; data[o + 1] = (c >> 5 & 63) * 255 / 63; data[o + 2] = (c & 31) * 255 / 31; data[o + 3] = 255;
    }
  }
  return { width, height, data };
}

/** A point of the picture as the panel's own coordinates, which `ui tap` takes. */
export function tapPoint({ rotated }, x, y) { return rotated ? [y, H - 1 - x] : [x, y]; }
