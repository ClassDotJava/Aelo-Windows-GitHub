"""Original Aelo pointer and interface sounds. SPDX-License-Identifier: CC0-1.0."""
from __future__ import annotations

from pathlib import Path
import math
import struct
import wave
import zlib

ROOT = Path(__file__).resolve().parents[1]
SIZES = (32, 64, 128)
POINTER = ((5, 3), (6, 26), (12, 20), (17, 29), (21, 27), (16, 18), (25, 17))
POINT = ((12, 3), (16, 3), (17, 13), (23, 12), (26, 15), (25, 23),
         (21, 28), (13, 28), (7, 21), (6, 17), (9, 15), (13, 20))
GRAB = ((6, 14), (7, 10), (10, 9), (10, 5), (13, 4), (16, 6), (18, 3), (22, 5),
        (23, 8), (26, 7), (28, 9), (27, 20), (22, 27), (13, 27), (6, 21))
CLOSED = ((7, 16), (8, 11), (12, 10), (12, 8), (18, 6), (23, 8), (27, 12),
          (27, 19), (24, 25), (12, 25), (7, 21))
TEXT = ((9, 5), (23, 5), (23, 8), (18, 8), (18, 24), (23, 24), (23, 27),
        (9, 27), (9, 24), (14, 24), (14, 8), (9, 8))
RESIZE = ((4, 16), (11, 9), (11, 14), (21, 14), (21, 9), (28, 16),
          (21, 23), (21, 18), (11, 18), (11, 23))


def rotate(points, degrees):
    angle = math.radians(degrees)
    c, s = math.cos(angle), math.sin(angle)
    return tuple((16 + (x - 16) * c - (y - 16) * s, 16 + (x - 16) * s + (y - 16) * c)
                 for x, y in points)


CURSORS = {
    "pointer": (POINTER, (5, 3)),
    "hand": (POINT, (14, 4)),
    "grab": (GRAB, (16, 15)),
    "grabbing": (CLOSED, (16, 15)),
    "text": (TEXT, (16, 16)),
    "sizewe": (RESIZE, (16, 16)),
    "sizens": (rotate(RESIZE, 90), (16, 16)),
    "sizenwse": (rotate(RESIZE, 45), (16, 16)),
    "sizenesw": (rotate(RESIZE, -45), (16, 16)),
    "frost_pointer": (((5, 3), (8, 26), (13, 20), (18, 28), (22, 25), (17, 18), (26, 15)), (5, 3)),
    "frost_hand": (POINT, (14, 4)),
    "rose_pointer": (((5, 3), (6, 25), (12, 20), (16, 27), (21, 28), (20, 23), (16, 17), (25, 17)), (5, 3)),
    "rose_hand": (POINT, (14, 4)),
}


def bitmap(points, size, fill=(246, 248, 251), outline=(27, 33, 43)):
    edges = tuple(zip(points, points[1:] + points[:1]))

    def sample(x, y):
        inside = False
        distance2 = 10000.
        for (x1, y1), (x2, y2) in edges:
            dx, dy = x2 - x1, y2 - y1
            if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * dx / dy:
                inside = not inside
            t = min(1., max(0., ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)))
            distance2 = min(distance2, (x - x1 - dx * t) ** 2 + (y - y1 - dy * t) ** 2)
        if inside:
            return fill
        if distance2 <= 1.15 ** 2:
            return outline
        return None

    image = bytearray()
    steps = (0.25, 0.75)
    for y in range(size):
        for x in range(size):
            hits = [color for dy in steps for dx in steps
                    if (color := sample((x + dx) * 32 / size, (y + dy) * 32 / size))]
            if hits:
                image.extend(round(sum(p[i] for p in hits) / len(hits)) for i in range(3))
                image.append(round(len(hits) * 255 / 4))
            else:
                image.extend(b'\0\0\0\0')
    return image


def png(image, size):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    scanlines = b''.join(b'\0' + image[y * size * 4:(y + 1) * size * 4] for y in range(size))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(scanlines, 9)) + chunk(b'IEND', b''))


def cur_image(image, size):
    bits = bytearray()
    masks = bytearray()
    for y in range(size - 1, -1, -1):
        mask = bytearray(size // 8)
        for x in range(size):
            i = (y * size + x) * 4
            r, g, b, a = image[i:i+4]
            bits.extend((b, g, r, a))
            if a == 0:
                mask[x // 8] |= 0x80 >> (x % 8)
        masks.extend(mask)
    header = struct.pack('<IiiHHIIiiII', 40, size, size * 2, 1, 32, 0, len(bits), 0, 0, 0, 0)
    return header + bits + masks


def cursors():
    mac = ROOT / 'cursors_mac'
    mac.mkdir(exist_ok=True)
    for name, (points, hotspot) in CURSORS.items():
        entries = []
        payloads = []
        offset = 6 + 16 * len(SIZES)
        for size in SIZES:
            if name.startswith("frost_"):
                image = bitmap(points, size, (31, 45, 68), (212, 240, 255))
            elif name.startswith("rose_"):
                image = bitmap(points, size, (255, 196, 221), (84, 36, 65))
            else:
                image = bitmap(points, size)
            (mac / f'aelo_{name}_{size}.png').write_bytes(png(image, size))
            data = cur_image(image, size)
            entries.append(struct.pack('<BBBBHHII', size, size, 0, 0,
                                       hotspot[0] * size // 32, hotspot[1] * size // 32, len(data), offset))
            payloads.append(data)
            offset += len(data)
        (ROOT / 'res' / f'aelo_{name}.cur').write_bytes(
            struct.pack('<HHH', 0, 2, len(SIZES)) + b''.join(entries + payloads))


SOUNDS = {
    'press': (.105, (460., 687.), .15, 25.),
    'toggle': (.126, (555., 832.), .13, 20.),
    'toast': (.225, (518., 775.), .12, 12.),
    'error': (.155, (260., 331.), .14, 16.),
}


def sounds():
    for name, (duration, frequencies, peak, decay) in SOUNDS.items():
        pcm = bytearray()
        count = round(44100 * duration)
        for frame in range(count):
            t = frame / 44100
            edge = min(1., t * 300., (duration - t) * 60.)
            tone = sum(math.sin(2 * math.pi * f * t) for f in frequencies) / len(frequencies)
            pcm.extend(struct.pack('<h', round(32767 * peak * edge * math.exp(-decay * t) * tone)))
        with wave.open(str(ROOT / 'app_settings/aurexa_audio' / f'aelo_{name}.wav'), 'wb') as output:
            output.setparams((1, 2, 44100, 0, 'NONE', 'not compressed'))
            output.writeframes(pcm)


if __name__ == '__main__':
    cursors()
    sounds()
