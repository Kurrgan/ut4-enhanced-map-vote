"""Draw the favorite button's stars: EnhancedMapVote/Icons/Star.png (filled) and StarOutline.png.

  python -B tools/make_icons.py

White on transparent; the plugin tints them. 52 px is the size they have on a 4K screen (26 units at scale 2).
"""
import math
import os
import struct
import zlib

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'EnhancedMapVote', 'Icons')
SIZE = 52
CENTER = (26.0, 28.0)  # below the middle: a star reaches further up than down
SAMPLES = 8            # per pixel and direction, for smooth edges


def star(radius):
    points = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = radius if i % 2 == 0 else radius * 0.46
        points.append((CENTER[0] + r * math.cos(a), CENTER[1] + r * math.sin(a)))
    return list(zip(points, points[1:] + points[:1]))


def inside(x, y, edges):
    hit = False
    for (ax, ay), (bx, by) in edges:
        if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            hit = not hit
    return hit


def distance(x, y, edges):
    best = 1e9
    for (ax, ay), (bx, by) in edges:
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best


def png(path, covers):
    rows = bytearray()
    for py in range(SIZE):
        rows.append(0)  # no row filter
        for px in range(SIZE):
            n = sum(covers(px + (i + 0.5) / SAMPLES, py + (j + 0.5) / SAMPLES)
                    for i in range(SAMPLES) for j in range(SAMPLES))
            rows += bytes((255, 255, 255, round(255 * n / SAMPLES ** 2)))

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))


def main():
    os.makedirs(OUT, exist_ok=True)
    filled = star(25.0)
    png(os.path.join(OUT, 'Star.png'), lambda x, y: inside(x, y, filled) or distance(x, y, filled) <= 1.0)
    outline = star(24.0)
    png(os.path.join(OUT, 'StarOutline.png'), lambda x, y: distance(x, y, outline) <= 1.6)
    print(OUT)


if __name__ == '__main__':
    main()
