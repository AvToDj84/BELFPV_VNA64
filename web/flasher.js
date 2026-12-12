// Web flasher for the LiteVNA 64: talks to Zeenko's bootloader (the NanoVNA V2 protocol) over Web Serial.
// The same steps as bootload_firmware.py of NanoVNA2-firmware: check the bootloader, set the flash address,
// send the image in blocks, reset. Nothing here touches the bootloader (0x08000000-0x08003FFF).
// SPDX-License-Identifier: GPL-3.0-or-later

export const APP_ADDR = 0x08004000;      // where the application starts, right behind the bootloader
export const APP_END = 0x08040000;       // the image must end here: above it the device reads 0xFF
export const CHUNK = 1200;               // bytes per round trip, as bootload_firmware.py
export const BLOCK = 255;                // bytes per FIFO write command

const concat = (a, b) => { const o = new Uint8Array(a.length + b.length); o.set(a); o.set(b, a.length); return o; };

/** A serial port with a read buffer and timeouts. `port` is a Web Serial SerialPort (or a mock of one). */
export class Link {
  constructor(port) { this.port = port; this.buf = new Uint8Array(0); this.waiters = []; this.closed = false; }
  async open() {
    await this.port.open({ baudRate: 115200 });          // the rate means nothing on USB CDC
    this.writer = this.port.writable.getWriter();
    this.reader = this.port.readable.getReader();
    this.pump();
  }
  async pump() {
    try {
      for (;;) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (value && value.length) { this.buf = concat(this.buf, value); this.wake(); }
      }
    } catch (e) { this.error = e; }
    this.closed = true; this.wake();
  }
  wake() { const w = this.waiters; this.waiters = []; for (const f of w) f(); }
  write(bytes) { return this.writer.write(bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes)); }
  flushInput() { this.buf = new Uint8Array(0); }
  /** n bytes, or null when they do not come within ms. */
  async read(n, ms) {
    const end = Date.now() + ms;
    while (this.buf.length < n) {
      if (this.closed) return null;
      const left = end - Date.now();
      if (left <= 0) return null;
      await new Promise((r) => { this.waiters.push(r); setTimeout(r, left); });
    }
    const out = this.buf.slice(0, n);
    this.buf = this.buf.slice(n);
    return out;
  }
  async close() {
    try { await this.reader.cancel(); } catch { /* already closed */ }
    try { this.reader.releaseLock(); } catch { /* */ }
    try { this.writer.releaseLock(); } catch { /* */ }
    try { await this.port.close(); } catch { /* */ }
  }
}

/** Ask the device what it is. bootloader: true only for the update mode (firmware major version 0xFF). */
export async function probe(link) {
  link.flushInput();
  await link.write(new Uint8Array(8));                    // reset the protocol to a known state
  await link.write([0x10, 0xf0, 0x10, 0xf1, 0x10, 0xf2, 0x10, 0xf3, 0x10, 0xf4]);   // read registers 0xF0-0xF4
  const r = await link.read(5, 2000);
  if (!r) return null;
  return { variant: r[0], protocol: r[1], hardware: r[2], major: r[3], minor: r[4], bootloader: r[3] === 0xff };
}

/** The serial number the chip reports, "xxxxxxxx-xxxxxxxx-xxxxxxxx", or null. */
export async function serialNumber(link) {
  link.flushInput();
  await link.write(new Uint8Array(8));
  await link.write([0x12, 0xd0, 0x12, 0xd4, 0x12, 0xd8]);
  const r = await link.read(12, 2000);
  if (!r) return null;
  const w = [0, 4, 8].map((o) => (r[o] | r[o + 1] << 8 | r[o + 2] << 16 | r[o + 3] << 24) >>> 0);
  return w.map((x) => x.toString(16).padStart(8, '0')).join('-');
}

/** One round trip's bytes: FIFO write commands of up to 255 bytes, then the "echo version" command. */
export function encodeChunk(data) {
  const parts = [];
  for (let o = 0; o < data.length; o += BLOCK) {
    const b = data.subarray(o, o + BLOCK);
    parts.push(Uint8Array.of(0x28, 0xe4, b.length), b);
  }
  parts.push(Uint8Array.of(0x0d));
  return parts.reduce(concat, new Uint8Array(0));
}

/** Check that a file looks like an image for this device. Returns the image padded to whole words,
 *  or throws an Error that says what is wrong. */
export function checkImage(bytes) {
  const size = APP_END - APP_ADDR;
  if (bytes.length < 1024) throw new Error('The file is too small to be a firmware image.');
  if (bytes.length > size) throw new Error(`The file is ${bytes.length} bytes; the most this device reads back is ${size}.`);
  const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const sp = dv.getUint32(0, true), reset = dv.getUint32(4, true);
  if (sp < 0x20000000 || sp > 0x20040000) throw new Error('The first word is not a valid stack address: this is not an image for the application area.');
  if (!(reset & 1) || reset < APP_ADDR || reset >= APP_END) throw new Error('The reset vector does not point into the application area: this is not an image for it.');
  const padded = new Uint8Array((bytes.length + 3) & ~3).fill(0xff);
  padded.set(bytes);
  return padded;
}

/** Write the image from APP_ADDR and reset the device. `image` has passed checkImage.
 *  onProgress(done, total) after each block. Throws if the device stops answering. */
export async function flash(link, image, onProgress = () => {}) {
  await link.write(Uint8Array.of(0x22, 0xe0, APP_ADDR & 255, APP_ADDR >> 8 & 255, APP_ADDR >> 16 & 255, APP_ADDR >>> 24));
  for (let o = 0; o < image.length; o += CHUNK) {
    await link.write(encodeChunk(image.subarray(o, o + CHUNK)));
    const ack = await link.read(1, 5000);                 // the device answers when the block is in flash
    if (!ack) throw new Error(`The device stopped answering at byte ${o}. Unplug it, enter update mode again and retry.`);
    onProgress(Math.min(o + CHUNK, image.length), image.length);
  }
  await link.write(Uint8Array.of(0x20, 0xef, 0x5e));     // reset into the new firmware
}

export async function sha256Hex(bytes) {
  const h = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  return [...h].map((x) => x.toString(16).padStart(2, '0')).join('');
}
