"""Proof of concept: extract each map's screenshot from UT4 map paks and save it as a PNG.

  python -B -I tools/extract_thumbnails.py <folder-with-paks> [--out DIR] [--library DIR]

Writes <MapName>.png next to the paks (or into --out). Paks are only read; nothing is unpacked to disk.
--library is the tools/ folder of ut4_blueprint_maker (pak reader); default: the sibling checkout.

The screenshot is the texture named by the map's `ScreenshotReference` asset registry tag, the same one the
game's map vote shows. Supported pixel formats: DXT1, DXT5, B8G8R8A8.
"""
import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

MAX_WIDTH = 512          # tiles are drawn about this wide
MAX_SIDE = 8192          # reject absurd sizes from a damaged or hostile file
BULK_AT_END = 0x01       # FByteBulkData flags
BULK_ZLIB = 0x02
BULK_SEPARATE_FILE = 0x100


def screenshot_reference(registry):
    """First non-empty ScreenshotReference tag value: '/Game/Path/Asset.Asset', or None."""
    for m in re.finditer(rb"ScreenshotReference\0", registry):
        (n,) = struct.unpack_from("<i", registry, m.end())
        if 1 < n < 1024:
            value = registry[m.end() + 4:m.end() + 4 + n - 1].decode("latin-1")
            path = re.search(r"/Game/[^'\" ]+", value)
            if path:
                return path.group()
    return None


def read_mips(data, pkg):
    """(pixel format, [(width, height, bytes), ...]) of the package's Texture2D, largest first."""
    textures = [(off, size) for _, cls, _, size, off in pkg.exports if pkg.cname(cls) == "Texture2D"]
    if not textures:
        raise ValueError("no Texture2D in the screenshot package")
    off, size = textures[0]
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
        if flags & (BULK_ZLIB | BULK_SEPARATE_FILE) or stored < 0:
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


def extract(pak, out_dir, px, Pkg):
    version, _mount, entries = px.read_index(pak)
    with open(pak, "rb") as f:
        def load(entry):
            return px.extract_one(f, entry, version)

        reference = None
        for name, entry in entries:
            if name.endswith("AssetRegistry.bin"):
                reference = screenshot_reference(load(entry))
        if not reference:
            return "skipped: the map has no screenshot set"
        wanted = "content/" + reference[len("/Game/"):].split(".")[0].lower() + ".uasset"
        asset = next((e for n, e in entries if n.lower().endswith(wanted)), None)
        if asset is None:
            return "skipped: %s is not in this pak (a stock texture?)" % reference
        data = load(asset)

    fmt, mips = read_mips(data, Pkg(data))
    # smallest mip that is still at least MAX_WIDTH wide, else the largest
    width, height, raw = next((m for m in reversed(mips) if m[0] >= MAX_WIDTH), mips[0])
    w, h, rgb = shrink(width, height, decode(fmt, width, height, raw), MAX_WIDTH)

    maps = [Path(n).stem for n, _ in entries if n.lower().endswith(".umap")]
    pak_name = pak.stem.replace("-WindowsNoEditor", "")
    map_name = next((m for m in maps if m.lower() == pak_name.lower()), maps[0] if maps else pak_name)
    target = out_dir / (map_name + ".png")
    write_png(target, w, h, rgb)
    return "%s  %dx%d from %s %dx%d, %d KB" % (target.name, w, h, fmt, width, height, target.stat().st_size // 1024)


def main():
    here = Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("paks", type=Path)
    ap.add_argument("--out", type=Path)
    ap.add_argument("--library", type=Path, default=here.parent.parent / "ut4_blueprint_maker" / "tools")
    a = ap.parse_args()
    sys.path.insert(0, str(a.library.resolve()))  # our own tools; -I leaves the script's folder off the path
    import pak_extract
    from pak_inspect import Pkg

    paks = sorted(a.paks.glob("*.pak"))
    if not paks:
        sys.exit("no .pak files in %s" % a.paks)
    out_dir = a.out or a.paks
    out_dir.mkdir(parents=True, exist_ok=True)
    failed = 0
    for pak in paks:
        try:
            print("%s: %s" % (pak.name, extract(pak, out_dir, pak_extract, Pkg)))
        except Exception as e:  # one bad pak must not stop the rest
            failed += 1
            print("%s: FAILED: %s" % (pak.name, e))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
