"""Build Cramwich's two pixel fonts as TrueType files with no dependencies.

    python3 Tools/make_pixel_font.py SourceArt/Fonts/CrumbPixel.ttf            # display face
    python3 Tools/make_pixel_font.py --text SourceArt/Fonts/CrumbPixelText.ttf # text face

"Crumb Pixel" (display: titles, headings, buttons, names, numbers): glyphs are drawn below as 5x7
bitmaps and emboldened (each pixel also fills the one to its right), so strokes are two pixels wide
like an arcade score font. Lowercase letters reuse the capitals.

"Crumb Pixel Text" (descriptions, rules, hints): the same capitals at one-pixel strokes, real
lowercase letters with descenders, and proportional widths, so running text reads as sentences.

One font pixel is 128 units and the em is 8 pixels, so Slate sizes 12/18/24/36 land on whole pixels.
"""
import struct
import sys
import time

G = {}


def glyph(ch, rows):
    G[ch] = [r.ljust(5, ".") for r in rows.strip().split()]


glyph("A", ".###. #...# #...# ##### #...# #...# #...#")
glyph("B", "####. #...# #...# ####. #...# #...# ####.")
glyph("C", ".###. #...# #.... #.... #.... #...# .###.")
glyph("D", "####. #...# #...# #...# #...# #...# ####.")
glyph("E", "##### #.... #.... ####. #.... #.... #####")
glyph("F", "##### #.... #.... ####. #.... #.... #....")
glyph("G", ".###. #...# #.... #.### #...# #...# .####")
glyph("H", "#...# #...# #...# ##### #...# #...# #...#")
glyph("I", ".###. ..#.. ..#.. ..#.. ..#.. ..#.. .###.")
glyph("J", "..### ...#. ...#. ...#. ...#. #..#. .##..")
glyph("K", "#...# #..#. #.#.. ##... #.#.. #..#. #...#")
glyph("L", "#.... #.... #.... #.... #.... #.... #####")
glyph("M", "#...# ##.## #.#.# #.#.# #...# #...# #...#")
glyph("N", "#...# #...# ##..# #.#.# #..## #...# #...#")
glyph("O", ".###. #...# #...# #...# #...# #...# .###.")
glyph("P", "####. #...# #...# ####. #.... #.... #....")
glyph("Q", ".###. #...# #...# #...# #.#.# #..#. .##.#")
glyph("R", "####. #...# #...# ####. #.#.. #..#. #...#")
glyph("S", ".#### #.... #.... .###. ....# ....# ####.")
glyph("T", "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..")
glyph("U", "#...# #...# #...# #...# #...# #...# .###.")
glyph("V", "#...# #...# #...# #...# #...# .#.#. ..#..")
glyph("W", "#...# #...# #...# #.#.# #.#.# #.#.# .#.#.")
glyph("X", "#...# #...# .#.#. ..#.. .#.#. #...# #...#")
glyph("Y", "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#..")
glyph("Z", "##### ....# ...#. ..#.. .#... #.... #####")
glyph("0", ".###. #...# #..## #.#.# ##..# #...# .###.")
glyph("1", "..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.")
glyph("2", ".###. #...# ....# ...#. ..#.. .#... #####")
glyph("3", "####. ....# ....# .###. ....# ....# ####.")
glyph("4", "...#. ..##. .#.#. #..#. ##### ...#. ...#.")
glyph("5", "##### #.... ####. ....# ....# #...# .###.")
glyph("6", "..##. .#... #.... ####. #...# #...# .###.")
glyph("7", "##### ....# ...#. ..#.. .#... .#... .#...")
glyph("8", ".###. #...# #...# .###. #...# #...# .###.")
glyph("9", ".###. #...# #...# .#### ....# ...#. .##..")
glyph("!", "..#.. ..#.. ..#.. ..#.. ..#.. ..... ..#..")
glyph('"', ".#.#. .#.#. ..... ..... ..... ..... .....")
glyph("#", ".#.#. .#.#. ##### .#.#. ##### .#.#. .#.#.")
glyph("$", "..#.. .#### #.#.. .###. ..#.# ####. ..#..")
glyph("%", "##... ##..# ...#. ..#.. .#... #..## ...##")
glyph("&", ".##.. #..#. #.#.. .#... #.#.# #..#. .##.#")
glyph("'", "..#.. ..#.. ..... ..... ..... ..... .....")
glyph("(", "...#. ..#.. .#... .#... .#... ..#.. ...#.")
glyph(")", ".#... ..#.. ...#. ...#. ...#. ..#.. .#...")
glyph("*", "..... ..#.. #.#.# .###. #.#.# ..#.. .....")
glyph("+", "..... ..#.. ..#.. ##### ..#.. ..#.. .....")
glyph(",", "..... ..... ..... ..... .##.. ..#.. .#...")
glyph("-", "..... ..... ..... ##### ..... ..... .....")
glyph(".", "..... ..... ..... ..... ..... .##.. .##..")
glyph("/", "..... ....# ...#. ..#.. .#... #.... .....")
glyph(":", "..... .##.. .##.. ..... .##.. .##.. .....")
glyph(";", "..... .##.. .##.. ..... .##.. ..#.. .#...")
glyph("<", "...#. ..#.. .#... #.... .#... ..#.. ...#.")
glyph("=", "..... ..... ##### ..... ##### ..... .....")
glyph(">", ".#... ..#.. ...#. ....# ...#. ..#.. .#...")
glyph("?", ".###. #...# ....# ...#. ..#.. ..... ..#..")
glyph("@", ".###. #...# ....# .##.# #.#.# #.#.# .###.")
glyph("[", ".###. .#... .#... .#... .#... .#... .###.")
glyph("\\", "..... #.... .#... ..#.. ...#. ....# .....")
glyph("]", ".###. ...#. ...#. ...#. ...#. ...#. .###.")
glyph("^", "..#.. .#.#. #...# ..... ..... ..... .....")
glyph("_", "..... ..... ..... ..... ..... ..... #####")
glyph("`", ".#... ..#.. ..... ..... ..... ..... .....")
glyph("{", "...## ..#.. ..#.. .#... ..#.. ..#.. ...##")
glyph("|", "..#.. ..#.. ..#.. ..#.. ..#.. ..#.. ..#..")
glyph("}", "##... ..#.. ..#.. ...#. ..#.. ..#.. ##...")
glyph("~", "..... ..... .#... #.#.# ...#. ..... .....")
glyph("▶", "#.... ##... ###.. ####. ###.. ##... #....")   # play arrow
glyph("◀", "...#. ..##. .###. ####. .###. ..##. ...#.")   # back arrow
glyph("▲", "..... ..#.. .###. ##### ..... ..... .....")
glyph("▼", "..... ..... ##### .###. ..#.. ..... .....")
glyph("♥", "..... .#.#. ##### ##### .###. ..#.. .....")   # heart
glyph("×", "..... #...# .#.#. ..#.. .#.#. #...# .....")   # multiply
glyph("•", "..... ..... .###. .###. .###. ..... .....")   # bullet
glyph("★", "..#.. ..#.. ##### .###. .#.#. #...# .....")   # star
glyph("·", "..... ..... ..... .##.. .##.. ..... .....")


# ---- lowercase for the text face: rows 0-6 sit on the baseline, rows 7-8 are descenders
LOWER = {}


def lower(ch, rows):
    LOWER[ch] = [r.ljust(5, ".") for r in rows.strip().split()]


lower("a", "..... ..... .###. ....# .#### #...# .####")
lower("b", "#.... #.... ####. #...# #...# #...# ####.")
lower("c", "..... ..... .#### #.... #.... #.... .####")
lower("d", "....# ....# .#### #...# #...# #...# .####")
lower("e", "..... ..... .###. #...# ##### #.... .####")
lower("f", "..##. .#... .#... ###.. .#... .#... .#...")
lower("g", "..... ..... .#### #...# #...# #...# .#### ....# .###.")
lower("h", "#.... #.... ####. #...# #...# #...# #...#")
lower("i", ".#... ..... ##... .#... .#... .#... .##..")
lower("j", "...#. ..... ..##. ...#. ...#. ...#. ...#. #..#. .##..")
lower("k", "#.... #.... #..#. #.#.. ##... #.#.. #..#.")
lower("l", "##... .#... .#... .#... .#... .#... ..##.")
lower("m", "..... ..... ####. #.#.# #.#.# #.#.# #.#.#")
lower("n", "..... ..... ####. #...# #...# #...# #...#")
lower("o", "..... ..... .###. #...# #...# #...# .###.")
lower("p", "..... ..... ####. #...# #...# #...# ####. #.... #....")
lower("q", "..... ..... .#### #...# #...# #...# .#### ....# ....#")
lower("r", "..... ..... #.##. ##..# #.... #.... #....")
lower("s", "..... ..... .#### #.... .###. ....# ####.")
lower("t", ".#... .#... ####. .#... .#... .#... ..###")
lower("u", "..... ..... #...# #...# #...# #...# .####")
lower("v", "..... ..... #...# #...# #...# .#.#. ..#..")
lower("w", "..... ..... #...# #...# #.#.# #.#.# .#.#.")
lower("x", "..... ..... #...# .#.#. ..#.. .#.#. #...#")
lower("y", "..... ..... #...# #...# #...# #...# .#### ....# .###.")
lower("z", "..... ..... ##### ...#. ..#.. .#... #####")

PX = 128          # units per font pixel
EM = 8 * PX       # 1024
ASC, DESC = EM, -2 * PX
DIGITS = set("0123456789")


# letters whose middle strokes would merge when emboldened are drawn bold by hand, 7 pixels wide
BOLD_OVERRIDE = {
    "M": "##...## ###.### ##.#.## ##.#.## ##...## ##...## ##...##",
    "W": "##...## ##...## ##...## ##.#.## ##.#.## ###.### ##...##",
    "N": "##..## ###.## ###.## ##.### ##.### ##..## ##..##",
}


def thin(rows):
    return [[c == "#" for c in r] for r in rows]


def bold(rows, ch=None):
    if ch in BOLD_OVERRIDE:
        return [[c == "#" for c in r] for r in BOLD_OVERRIDE[ch].split()]
    out = []
    for r in rows:
        bits = [c == "#" for c in r] + [False]
        out.append([bits[i] or (i > 0 and bits[i - 1]) for i in range(len(bits))])
    return out   # 6 columns


def contours_for(bits, xshift):
    """One clockwise rectangle per horizontal run, merged down identical runs."""
    runs = {}
    rects = []
    for r, row in enumerate(bits):
        c = 0
        cur = {}
        while c < len(row):
            if row[c]:
                c0 = c
                while c < len(row) and row[c]:
                    c += 1
                cur[(c0, c)] = r
            c += 1
        for key, start in list(runs.items()):
            if key not in cur:
                rects.append((key[0], key[1], start, r))
                del runs[key]
        for key in cur:
            runs.setdefault(key, r)
    for key, start in runs.items():
        rects.append((key[0], key[1], start, len(bits)))
    out = []
    for c0, c1, r0, r1 in rects:
        x0, x1 = (c0 - xshift) * PX, (c1 - xshift) * PX
        y1, y0 = (7 - r0) * PX, (7 - r1) * PX      # rows 7-8 fall below the baseline
        out.append([(x0, y0), (x0, y1), (x1, y1), (x1, y0)])   # clockwise, y up
    return out


def build_glyphs(text_face=False):
    glyphs = [(".notdef", [[(0, 0), (0, 7 * PX), (5 * PX, 7 * PX), (5 * PX, 0)],
                           [(PX, PX), (4 * PX, PX), (4 * PX, 6 * PX), (PX, 6 * PX)]], 6 * PX),
              ("space", [], (3 if text_face else 4) * PX)]
    cmap = {32: 1, 0xA0: 1}
    source = dict(G)
    if text_face:
        source.update(LOWER)
    for ch in sorted(source, key=ord):
        bits = thin(source[ch]) if text_face else bold(source[ch], ch)
        ncol = len(bits[0])
        cols = [i for i in range(ncol) if any(row[i] for row in bits)]
        if ch in DIGITS or (ch.isalpha() and not text_face):
            xmin, width = 0, ncol          # tabular digits; the display face is monospaced
        else:
            xmin, width = min(cols), max(cols) - min(cols) + 1   # proportional
        gid = len(glyphs)
        glyphs.append((ch, contours_for(bits, xmin), (width + 1) * PX))
        cmap[ord(ch)] = gid
        if ch.isalpha() and not text_face:
            cmap[ord(ch.lower())] = gid
    return glyphs, cmap


def pack_glyf(contours):
    if not contours:
        return b"", (0, 0, 0, 0)
    pts = [p for c in contours for p in c]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    bbox = (min(xs), min(ys), max(xs), max(ys))
    data = struct.pack(">hhhhh", len(contours), *bbox)
    end = -1
    for c in contours:
        end += len(c)
        data += struct.pack(">H", end)
    data += struct.pack(">H", 0)                 # no instructions
    data += bytes([0x01] * len(pts))             # on-curve, 16-bit deltas
    px = py = 0
    xd, yd = b"", b""
    for x, y in pts:
        xd += struct.pack(">h", x - px)
        yd += struct.pack(">h", y - py)
        px, py = x, y
    data += xd + yd
    return data, bbox


def cmap_table(cmap):
    codes = sorted(c for c in cmap if c <= 0xFFFF)
    segs = []
    for c in codes:
        g = cmap[c]
        if segs and c == segs[-1][1] + 1 and g == segs[-1][2] + (c - segs[-1][0]):
            segs[-1][1] = c
        else:
            segs.append([c, c, g])
    segs.append([0xFFFF, 0xFFFF, 0])
    n = len(segs)
    sr = 2 ** (n.bit_length() - 1) * 2
    sub = struct.pack(">HHHHHHH", 4, 0, 0, n * 2, sr, (sr // 2).bit_length() - 1, n * 2 - sr)
    sub += b"".join(struct.pack(">H", s[1]) for s in segs) + struct.pack(">H", 0)
    sub += b"".join(struct.pack(">H", s[0]) for s in segs)
    sub += b"".join(struct.pack(">H", (s[2] - s[0]) % 65536 if s[0] != 0xFFFF else 1) for s in segs)
    sub += b"".join(struct.pack(">H", 0) for s in segs)
    sub = sub[:2] + struct.pack(">H", len(sub)) + sub[4:]
    return struct.pack(">HHHHI", 0, 1, 3, 1, 12) + sub


def name_table(family, style):
    names = {1: family, 2: style, 3: f"{family} {style} 1.0", 4: f"{family} {style}", 5: "Version 1.0",
             6: family.replace(" ", "") + "-" + style}
    recs, strings = b"", b""
    for nid, s in names.items():
        enc = s.encode("utf-16-be")
        recs += struct.pack(">HHHHHH", 3, 1, 0x409, nid, len(enc), len(strings))
        strings += enc
    return struct.pack(">HHH", 0, len(names), 6 + 12 * len(names)) + recs + strings


def checksum(b):
    b += b"\0" * (-len(b) % 4)
    return sum(struct.unpack(">%dI" % (len(b) // 4), b)) & 0xFFFFFFFF


def build(path, text_face=False):
    glyphs, cmap = build_glyphs(text_face)
    glyf, loca, bboxes = b"", [], []
    for _, contours, _ in glyphs:
        loca.append(len(glyf))
        data, bb = pack_glyf(contours)
        glyf += data + b"\0" * (-len(data) % 4)
        bboxes.append(bb)
    loca.append(len(glyf))
    advs = [g[2] for g in glyphs]
    real = [b for b, g in zip(bboxes, glyphs) if g[1]]
    xmin, ymin = min(b[0] for b in real), min(b[1] for b in real)
    xmax, ymax = max(b[2] for b in real), max(b[3] for b in real)
    npts = max(sum(len(c) for c in g[1]) for g in glyphs)
    ncont = max(len(g[1]) for g in glyphs)
    now = int(time.time()) + 2082844800

    t = {}
    t[b"head"] = struct.pack(">IIIIHHqqhhhhHHhhh", 0x00010000, 0x00010000, 0, 0x5F0F3CF5, 0x000B, EM,
                             now, now, xmin, ymin, xmax, ymax, 0, 8, 2, 1, 0)
    t[b"hhea"] = struct.pack(">IhhhHhhhhhhhhhhhH", 0x00010000, ASC, DESC, 0, max(advs), 0,
                             min(a - (b[2] - b[0]) for a, b in zip(advs, bboxes)), xmax, 1, 0, 0, 0, 0, 0, 0, 0,
                             len(glyphs))
    t[b"maxp"] = struct.pack(">IHHHHHHHHHHHHHH", 0x00010000, len(glyphs), npts, ncont, 0, 0, 2, 0, 0, 0, 0, 0,
                             0, 0, 0)
    os2 = struct.pack(">HhHHH", 3, int(sum(advs) / len(advs)), 400 if text_face else 700, 5, 0)
    os2 += struct.pack(">hhhhhhhh", 650, 700, 0, 140, 650, 700, 0, 480)
    os2 += struct.pack(">hh", PX, 3 * PX) + struct.pack(">h", 0) + bytes(10)
    os2 += struct.pack(">IIII", 1, 0, 0, 0) + b"CRMW"
    os2 += struct.pack(">HHH", 0x0020, 32, 0xFFFF if max(cmap) > 0xFFFF else max(cmap))
    os2 += struct.pack(">hhhHH", ASC, DESC, 0, ASC, -DESC)
    os2 += struct.pack(">II", 1, 0) + struct.pack(">hhHHH", 7 * PX, 7 * PX, 0, 32, 2)
    assert len(os2) == 96, len(os2)
    t[b"OS/2"] = os2
    t[b"hmtx"] = b"".join(struct.pack(">Hh", a, b[0]) for a, b in zip(advs, bboxes))
    t[b"cmap"] = cmap_table(cmap)
    t[b"loca"] = b"".join(struct.pack(">I", o) for o in loca)
    t[b"glyf"] = glyf
    t[b"name"] = name_table("Crumb Pixel Text" if text_face else "Crumb Pixel", "Regular")
    t[b"post"] = struct.pack(">IIhhIIIII", 0x00030000, 0, -PX, PX, 0, 0, 0, 0, 0)

    tags = sorted(t)
    n = len(tags)
    sr = 2 ** (n.bit_length() - 1) * 16
    header = struct.pack(">IHHHH", 0x00010000, n, sr, (sr // 16).bit_length() - 1, n * 16 - sr)
    offset = 12 + 16 * n
    dirs, body = b"", b""
    for tag in tags:
        data = t[tag]
        dirs += struct.pack(">4sIII", tag, checksum(data), offset + len(body), len(data))
        body += data + b"\0" * (-len(data) % 4)
    font = bytearray(header + dirs + body)
    head_off = 12 + 16 * n + sum(len(t[x]) + (-len(t[x]) % 4) for x in tags[:tags.index(b"head")])
    adj = (0xB1B0AFBA - checksum(bytes(font))) & 0xFFFFFFFF
    font[head_off + 8:head_off + 12] = struct.pack(">I", adj)
    with open(path, "wb") as f:
        f.write(font)
    print(f"wrote {path}: {len(glyphs)} glyphs, {len(font)} bytes")


if __name__ == "__main__":
    import os
    args = [a for a in sys.argv[1:] if a != "--text"]
    text = "--text" in sys.argv[1:]
    out = args[0] if args else ("CrumbPixelText.ttf" if text else "CrumbPixel.ttf")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    build(out, text)
