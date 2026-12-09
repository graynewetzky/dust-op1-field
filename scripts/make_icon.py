"""Draws thumbs/dust.png, the catalog picture: 300 x 240 (5:4), RGBA on a transparent ground: a rack-mounted sampler
with a green display that says DUST, two level bars, four knobs and a row of keys. Needs only Python 3, and is
deterministic.
   python3 -I scripts/make_icon.py thumbs/dust.png"""
import struct
import sys
import zlib

W, H, SS = 300, 240, 4                                  # drawn SS times as large, then averaged down
INK, PANEL, EAR, EDGE = (0x14, 0x14, 0x13), (0x3A, 0x39, 0x36), (0x2A, 0x29, 0x27), (0x5C, 0x59, 0x50)
GLASS, GHOST, LIT = (0x0B, 0x22, 0x0D), (0x1C, 0x44, 0x1B), (0x8C, 0xE8, 0x6A)
CREAM, SHADE, ORANGE = (0xE5, 0xD9, 0xBC), (0xB5, 0xA8, 0x8A), (0xF0, 0x72, 0x28)
GLYPH = {
    "D": ("xxxx.", "x...x", "x...x", "x...x", "x...x", "x...x", "xxxx."),
    "U": ("x...x", "x...x", "x...x", "x...x", "x...x", "x...x", ".xxx."),
    "S": (".xxxx", "x....", "x....", ".xxx.", "....x", "....x", "xxxx."),
    "T": ("xxxxx", "..x..", "..x..", "..x..", "..x..", "..x..", "..x.."),
}


class Picture:
    def __init__(self):
        self.p = [[None] * (W * SS) for _ in range(H * SS)]

    def box(self, x, y, w, h, colour, r=0):
        """A box with corners rounded by r, in the picture's own pixels (fractions allowed)."""
        x0, y0, x1, y1, r = x * SS, y * SS, (x + w) * SS, (y + h) * SS, r * SS
        for py in range(int(y0), int(y1)):
            for px in range(int(x0), int(x1)):
                cx, cy = px + 0.5, py + 0.5
                dx, dy = max(x0 + r - cx, cx - (x1 - r), 0), max(y0 + r - cy, cy - (y1 - r), 0)
                if dx * dx + dy * dy <= r * r or r == 0:
                    self.p[py][px] = colour

    def disc(self, cx, cy, r, colour):
        self.box(cx - r, cy - r, 2 * r, 2 * r, colour, r)

    def text(self, text, x, y, dot, gap, colour):
        """Dot-matrix letters: each dot a square of `dot` with `gap` of glass round it."""
        for n, ch in enumerate(text):
            for row, bits in enumerate(GLYPH[ch]):
                for col, bit in enumerate(bits):
                    if bit == "x":
                        self.box(x + (n * 6 + col) * dot, y + row * dot, dot - gap, dot - gap, colour)

    def png(self):
        rows = []
        for y in range(H):
            row = bytearray([0])
            for x in range(W):
                got = [c for sy in range(SS) for c in self.p[y * SS + sy][x * SS:(x + 1) * SS] if c is not None]
                if got:
                    row += bytes(int(round(sum(c[i] for c in got) / len(got))) for i in range(3))
                    row.append(int(round(255 * len(got) / (SS * SS))))
                else:
                    row += b"\0\0\0\0"
            rows.append(bytes(row))

        def chunk(tag, data):
            return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


def main(path):
    p = Picture()
    p.box(6, 28, 288, 184, INK, 12)                     # the outline, then the ears and the faceplate
    p.box(11, 33, 278, 174, EAR, 8)
    p.box(34, 33, 232, 174, INK)
    p.box(38, 33, 224, 174, PANEL)
    p.box(38, 33, 224, 4, EDGE)
    for x in (17, 271):                                 # the rack's slots
        for y in (52, 172):
            p.box(x, y, 12, 17, INK, 6)

    p.box(48, 46, 204, 86, INK, 6)                      # the display
    p.box(53, 51, 194, 76, GLASS, 3)
    p.text("DUST", 64, 61, 7.5, 1, LIT)
    for i in range(8):                                  # its level bar
        p.box(64 + 21.5 * i, 117, 18, 5, LIT if i < 6 else GHOST)

    for i, cap in enumerate((CREAM, CREAM, CREAM, ORANGE)):       # four knobs
        cx = 70 + 53.4 * i
        p.disc(cx, 157, 18, INK)
        p.disc(cx, 157, 14, cap)
        p.box(cx - 2, 144, 4, 12, INK)
    for i in range(8):                                  # a row of keys, one of them orange
        p.box(50 + 25.4 * i, 182, 22, 18, INK, 3)
        p.box(53 + 25.4 * i, 185, 16, 12, ORANGE if i == 0 else SHADE, 1.5)
    with open(path, "wb") as f:
        f.write(p.png())


if __name__ == "__main__":
    main(sys.argv[1])
