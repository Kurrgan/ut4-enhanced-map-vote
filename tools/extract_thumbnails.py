"""Extract each map's screenshot from UT4 map paks and save it as a PNG.

  python -B -I tools/extract_thumbnails.py <folder-with-paks> [--out DIR] [--width N] [--library DIR]

Writes <MapName>.png next to the paks (or into --out). Paks are only read; nothing is unpacked to disk.
--width is the widest a picture may be (default 384; smaller screenshots are not enlarged).
--library is the tools/ folder of ut4_blueprint_maker (pak reader); default: the sibling checkout.

Each map file (.umap) names its own screenshot (`ScreenshotReference` on its level summary), the one the game's map
vote shows, so a pak with several maps gives each its own picture. Two paks with a map of the same name: the first
wins and the clash is listed at the end, as are PNGs in the output folder that this run did not write.
Supported pixel formats: DXT1, DXT5, B8G8R8A8.
"""
import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

MAX_WIDTH = 384          # default; looked good in game, smaller download than 512
MAX_HEIGHT = 1024        # the plugin refuses anything taller
MAX_SIDE = 8192          # reject absurd sizes from a damaged or hostile file
BULK_AT_END = 0x01       # FByteBulkData flags
BULK_ZLIB = 0x02
BULK_SEPARATE_FILE = 0x100
BULK_BIT_WINDOW = 0x200  # another compression


def screenshot_reference(pkg):
    """The map package's ScreenshotReference ('/Game/Path/Asset.Asset'), or None."""
    for _, cls, _, size, off in pkg.exports:
        if pkg.cname(cls) == "UTLevelSummary":
            for name, _type, value in pkg.cdo_props(off, size):
                if name == "ScreenshotReference":
                    path = re.search(r"/Game/[^'\" ]+", value)
                    return path.group() if path else None
    return None


def read_mips(data, pkg, wanted):
    """(pixel format, [(width, height, bytes), ...]) of the package's Texture2D, largest first."""
    textures = [(name, off, size) for name, cls, _, size, off in pkg.exports if pkg.cname(cls) == "Texture2D"]
    if not textures:
        raise ValueError("no Texture2D in the screenshot package")
    _, off, size = next((t for t in textures if t[0].lower() == wanted.lower()), textures[0])
    bulk_start = max(o + s for _, _, _, s, o in pkg.exports)  # end of exports: where end-of-file payloads begin

    # Cooked platform data starts with: SizeX, SizeY, NumSlices, FString "PF_...", FirstMip, NumMips
    m = re.compile(rb"PF_[A-Za-z0-9_]+\0").search(data, off, off + size)
    if not m:
        raise ValueError("no cooked pixel data found")
    fmt = m.group()[:-1].decode()
    pos = m.end()
    _first, count = struct.unpack_from("<ii", data, pos)
    pos += 8
    if not 0 < count <= 16:
        raise ValueError("unexpected mip count %d" % count)
    mips = []
    for _ in range(count):
        _cooked, flags, _elements, stored, offset = struct.unpack_from("<iIiiq", data, pos)
        pos += 24
        if flags & (BULK_ZLIB | BULK_SEPARATE_FILE | BULK_BIT_WINDOW) or stored < 0:
            raise ValueError("unsupported bulk data flags 0x%x" % flags)
        if flags & BULK_AT_END:
            start = bulk_start + offset
        else:
            start = pos
            pos += stored
        payload = data[start:start + stored]
        width, height = struct.unpack_from("<ii", data, pos)
        pos += 8
        if len(payload) != stored or not (0 < width <= MAX_SIDE and 0 < height <= MAX_SIDE):
            raise ValueError("mip data out of bounds")
        mips.append((width, height, payload))
    return fmt, mips


def _rgb565(v):
    r, g, b = v >> 11, (v >> 5) & 63, v & 31
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def decode(fmt, width, height, raw):
    """RGB bytes, row by row. Alpha is dropped: a thumbnail is opaque."""
    out = bytearray(width * height * 3)
    if fmt == "PF_B8G8R8A8":
        if len(raw) < width * height * 4:
            raise ValueError("pixel data too short")
        n = width * height * 4
        out[0::3], out[1::3], out[2::3] = raw[2:n:4], raw[1:n:4], raw[0:n:4]
        return bytes(out)
    if fmt not in ("PF_DXT1", "PF_DXT5"):
        raise ValueError("unsupported pixel format " + fmt)
    block, skip = (8, 0) if fmt == "PF_DXT1" else (16, 8)  # DXT5 puts 8 bytes of alpha before the colors
    across, down = (width + 3) // 4, (height + 3) // 4
    if len(raw) < across * down * block:
        raise ValueError("pixel data too short")
    for by in range(down):
        for bx in range(across):
            c0, c1, bits = struct.unpack_from("<HHI", raw, (by * across + bx) * block + skip)
            a, b = _rgb565(c0), _rgb565(c1)
            if c0 > c1 or fmt == "PF_DXT5":
                colors = (a, b, tuple((2 * x + y) // 3 for x, y in zip(a, b)),
                          tuple((x + 2 * y) // 3 for x, y in zip(a, b)))
            else:
                colors = (a, b, tuple((x + y) // 2 for x, y in zip(a, b)), (0, 0, 0))
            for i in range(16):
                x, y = bx * 4 + i % 4, by * 4 + i // 4
                if x < width and y < height:
                    p = (y * width + x) * 3
                    out[p:p + 3] = bytes(colors[(bits >> (2 * i)) & 3])
    return bytes(out)


def shrink(width, height, rgb, max_width):
    """Area-average down to max_width, keeping the shape."""
    if width <= max_width:
        return width, height, rgb
    new_w, new_h = max_width, max(1, round(height * max_width / width))
    xs = [i * width // new_w for i in range(new_w + 1)]
    ys = [i * height // new_h for i in range(new_h + 1)]
    out = bytearray()
    for y in range(new_h):
        rows = [rgb[r * width * 3:(r + 1) * width * 3] for r in range(ys[y], ys[y + 1])]
        for x in range(new_w):
            a, b = xs[x] * 3, xs[x + 1] * 3
            n = (xs[x + 1] - xs[x]) * len(rows)
            for c in range(3):
                out.append((sum(sum(row[a + c:b:3]) for row in rows) + n // 2) // n)
    return new_w, new_h, bytes(out)


def write_png(path, width, height, rgb):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    scanlines = b"".join(b"\0" + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(scanlines, 9)) + chunk(b"IEND", b""))


def picture(data, pkg, wanted, max_width):
    """(width, height, rgb, source description) of the screenshot texture, sized for the plugin."""
    fmt, mips = read_mips(data, pkg, wanted)
    # smallest mip that is still at least max_width wide, else the largest
    width, height, raw = next((m for m in reversed(mips) if m[0] >= max_width), mips[0])
    limit = max(1, min(max_width, MAX_HEIGHT * width // height))
    w, h, rgb = shrink(width, height, decode(fmt, width, height, raw), limit)
    return w, h, rgb, "%s %dx%d" % (fmt, width, height)


def extract(pak, out_dir, max_width, written, clashes, px, Pkg):
    """Write a PNG for each map in the pak that has a screenshot. Prints one line per map; returns failures."""
    version, mount, entries = px.read_index(pak)
    maps = [(n, e) for n, e in entries if n.lower().endswith(".umap")]
    if not maps:
        print("%s: no map in this pak" % pak.name)
    failed = 0
    with open(pak, "rb") as f:
        for path, entry in maps:
            name = Path(path).stem
            label = "%s: %s" % (pak.name, name)
            try:
                data = px.extract_one(f, entry, version)
                reference = screenshot_reference(Pkg(data))
                if not reference:
                    print("%s: skipped, the map has no screenshot set" % label)
                    continue
                package, _, obj = reference.partition(".")
                # the game's own content folder, not a plugin's Content/
                wanted = "/unrealtournament/content/" + package[len("/Game/"):].lower() + ".uasset"
                asset = next((e for n, e in entries if (mount + n).lower().endswith(wanted)), None)
                if asset is None:
                    print("%s: skipped, %s is not in this pak (a stock texture?)" % (label, reference))
                    continue
                if name.lower() in written:
                    clashes.append("%s: %s already written from %s, not replaced" % (pak.name, name, written[name.lower()]))
                    print("%s: skipped, another pak already gave a picture for this name" % label)
                    continue
                data = px.extract_one(f, asset, version)
                w, h, rgb, source = picture(data, Pkg(data), obj or package.rsplit("/", 1)[-1], max_width)
                target = out_dir / (name + ".png")
                write_png(target, w, h, rgb)
                written[name.lower()] = pak.name
                print("%s: %s  %dx%d from %s, %d KB" % (pak.name, target.name, w, h, source, target.stat().st_size // 1024))
            except Exception as e:  # one bad map must not stop the rest
                failed += 1
                print("%s: FAILED: %s" % (label, e))
    return failed


def main():
    here = Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("paks", type=Path)
    ap.add_argument("--out", type=Path)
    ap.add_argument("--width", type=int, default=MAX_WIDTH)
    ap.add_argument("--library", type=Path, default=here.parent.parent / "ut4_blueprint_maker" / "tools")
    a = ap.parse_args()
    if not 64 <= a.width <= 1024:
        sys.exit("--width must be from 64 to 1024")
    sys.path.insert(0, str(a.library.resolve()))  # our own tools; -I leaves the script's folder off the path
    import pak_extract
    from pak_inspect import Pkg

    paks = sorted(a.paks.glob("*.pak"))
    if not paks:
        sys.exit("no .pak files in %s" % a.paks)
    out_dir = a.out or a.paks
    out_dir.mkdir(parents=True, exist_ok=True)
    failed = 0
    written, clashes = {}, []  # lower-case map name -> pak it came from
    for pak in paks:
        try:
            failed += extract(pak, out_dir, a.width, written, clashes, pak_extract, Pkg)
        except Exception as e:  # one bad pak must not stop the rest
            failed += 1
            print("%s: FAILED: %s" % (pak.name, e))
    print("\n%d pictures written, %d failures" % (len(written), failed))
    if clashes:
        print("Same map name in more than one pak:")
        for line in clashes:
            print("  " + line)
    old = sorted(p.name for p in out_dir.glob("*.png") if p.stem.lower() not in written)
    if old:
        print("In the output folder but not written by this run (old?): " + ", ".join(old))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
