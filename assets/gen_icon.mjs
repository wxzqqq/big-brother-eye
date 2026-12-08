import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));

function crc32(buf) {
    let crc = 0xffffffff;
    for (let i = 0; i < buf.length; i++) {
        crc ^= buf[i];
        for (let j = 0; j < 8; j++) {
            crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
        }
    }
    return (crc ^ 0xffffffff) >>> 0;
}

function pngChunk(type, data) {
    const typeBuf = Buffer.from(type, 'ascii');
    const lenBuf = Buffer.alloc(4);
    lenBuf.writeUInt32BE(data.length, 0);
    const body = Buffer.concat([typeBuf, data]);
    const crcBuf = Buffer.alloc(4);
    crcBuf.writeUInt32BE(crc32(body), 0);
    return Buffer.concat([lenBuf, body, crcBuf]);
}

function makePngRgba(size) {
    const raw = Buffer.alloc((size * 4 + 1) * size);
    let offset = 0;
    for (let y = 0; y < size; y++) {
        raw[offset++] = 0;
        const ny = (y / (size - 1)) * 2.0 - 1.0;
        for (let x = 0; x < size; x++) {
            const nx = (x / (size - 1)) * 2.0 - 1.0;
            const box = Math.max(Math.abs(nx), Math.abs(ny));
            const corner = Math.hypot(Math.max(0, Math.abs(nx) - 0.72), Math.max(0, Math.abs(ny) - 0.72));
            if (corner > 0.28) {
                raw[offset++] = 0;
                raw[offset++] = 0;
                raw[offset++] = 0;
                raw[offset++] = 0;
                continue;
            }

            let r = 8, g = 8, b = 9, a = 255;
            if (corner > 0.23 || box > 0.94) {
                r = 85; g = 18; b = 22;
            }

            const arch = Math.max(0.0, 1.0 - Math.pow(nx / 0.86, 2));
            const eyelid = 0.56 * Math.pow(arch, 0.78);
            if (Math.abs(ny) < eyelid) {
                const dist = Math.hypot(nx, ny * 1.08);
                const ang = Math.atan2(ny, nx);
                if (dist < 0.22) {
                    r = 3; g = 3; b = 4;
                } else if (dist < 0.54) {
                    if (Math.sin(ang * 14.0) > 0.05) {
                        r = 215; g = 30; b = 38;
                    } else {
                        r = 242; g = 240; b = 240;
                    }
                    if (dist > 0.48) {
                        r = Math.floor(r * 0.65);
                        g = Math.floor(g * 0.45);
                        b = Math.floor(b * 0.45);
                    }
                } else {
                    const v = Math.floor(235 * Math.max(0.25, 1.0 - dist * 0.75));
                    r = v; g = v; b = v;
                }

                const lidDist = eyelid - Math.abs(ny);
                if (lidDist < 0.08) {
                    const f = Math.max(0.25, lidDist / 0.08);
                    r = Math.floor(r * f);
                    g = Math.floor(g * f);
                    b = Math.floor(b * f);
                }
            }

            raw[offset++] = r;
            raw[offset++] = g;
            raw[offset++] = b;
            raw[offset++] = a;
        }
    }

    const ihdr = Buffer.alloc(13);
    ihdr.writeUInt32BE(size, 0);
    ihdr.writeUInt32BE(size, 4);
    ihdr[8] = 8;
    ihdr[9] = 6;
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;

    const idat = zlib.deflateSync(raw, { level: 9 });
    const sig = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
    return Buffer.concat([sig, pngChunk('IHDR', ihdr), pngChunk('IDAT', idat), pngChunk('IEND', Buffer.alloc(0))]);
}

const sizes = [16, 32, 48, 256];
const images = sizes.map(s => ({ size: s, png: makePngRgba(s) }));
const header = Buffer.alloc(6);
header.writeUInt16LE(0, 0);
header.writeUInt16LE(1, 2);
header.writeUInt16LE(images.length, 4);

let dataOffset = 6 + 16 * images.length;
const entries = [];
const payloads = [];

for (const img of images) {
    const e = Buffer.alloc(16);
    e[0] = img.size === 256 ? 0 : img.size;
    e[1] = img.size === 256 ? 0 : img.size;
    e[2] = 0;
    e[3] = 0;
    e.writeUInt16LE(1, 4);
    e.writeUInt16LE(32, 6);
    e.writeUInt32LE(img.png.length, 8);
    e.writeUInt32LE(dataOffset, 12);
    entries.push(e);
    payloads.push(img.png);
    dataOffset += img.png.length;
}

const outPath = path.join(__dirname, 'eye.ico');
fs.writeFileSync(outPath, Buffer.concat([header, ...entries, ...payloads]));
fs.writeFileSync(path.join(__dirname, 'logo.png'), makePngRgba(160));
