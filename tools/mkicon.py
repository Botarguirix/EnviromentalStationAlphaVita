"""Icono propio 128x128 de la LiveArea (PNG de 8 bits en modo paleta, sin tRNS): una estacion espacial simple."""
import struct, sys, zlib
W = H = 128
pal = [(10, 12, 24), (40, 60, 110), (120, 200, 255), (255, 120, 200), (240, 240, 240)] + [(0, 0, 0)] * 251
px = bytearray()
for y in range(H):
    px.append(0)
    for x in range(W):
        c = 0
        dx, dy = x - 64, y - 64
        if 30 * 30 < dx * dx + dy * dy < 44 * 44: c = 1
        if abs(dx) < 8 and abs(dy) < 52: c = 2
        if abs(dy) < 6 and abs(dx) < 52: c = 2
        if dx * dx + dy * dy < 12 * 12: c = 3
        if (x * 7 + y * 13) % 97 == 0 and c == 0: c = 4
        px.append(c)
def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 3, 0, 0, 0)) + ch(b'PLTE', bytes(sum(pal, ()))) + ch(b'IDAT', zlib.compress(bytes(px), 9)) + ch(b'IEND', b'')
open(sys.argv[1], 'wb').write(png)
