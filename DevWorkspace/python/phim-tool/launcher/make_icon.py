"""Vẽ phim.ico (16/24/32/48/256 px) bằng Python thuần — máy không cần Pillow.

Hình: ô vuông bo góc màu đỏ, lỗ phim hai bên, mũi tên tải xuống màu trắng.
Chạy:  python make_icon.py   → ghi ..\\phim.ico
"""
import os
import struct
import zlib

SIZES = (16, 24, 32, 48, 256)
SS = 4                                   # lấy mẫu 4x4 mỗi điểm ảnh cho mép mịn
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "phim.ico")


def rounded(x, y, x0, y0, x1, y1, r):
    if not (x0 <= x <= x1 and y0 <= y <= y1):
        return False
    cx = min(max(x, x0 + r), x1 - r)
    cy = min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def in_tri(x, y, a, b, c):
    def s(p, q):
        return (x - q[0]) * (p[1] - q[1]) - (p[0] - q[0]) * (y - q[1])
    d1, d2, d3 = s(a, b), s(b, c), s(c, a)
    return not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0))


def color_at(x, y, n):
    """Màu (r, g, b, a) tại toạ độ (x, y) trong ô [0,1]²."""
    if not rounded(x, y, 0.03, 0.03, 0.97, 0.97, 0.18):
        return (0, 0, 0, 0)
    white = (255, 255, 255, 255)
    # mũi tên + khay
    if 0.42 <= x <= 0.58 and 0.18 <= y <= 0.50:
        return white
    if in_tri(x, y, (0.24, 0.46), (0.76, 0.46), (0.50, 0.72)):
        return white
    if rounded(x, y, 0.24, 0.78, 0.76, 0.87, 0.03):
        return white
    # lỗ phim hai bên (bỏ ở cỡ nhỏ, nhìn sẽ nhoè)
    if n >= 32:
        for cx in (0.13, 0.87):
            for cy in (0.20, 0.35, 0.50, 0.65, 0.80):
                if abs(x - cx) <= 0.04 and abs(y - cy) <= 0.045:
                    return (110, 10, 10, 255)
    t = y                                   # nền đỏ chuyển màu từ trên xuống
    return (int(239 + (183 - 239) * t), int(83 + (28 - 83) * t), int(80 + (28 - 80) * t), 255)


def render(n):
    px = []
    for j in range(n):
        row = []
        for i in range(n):
            acc = [0, 0, 0, 0]
            for sj in range(SS):
                for si in range(SS):
                    r, g, b, a = color_at((i + (si + 0.5) / SS) / n, (j + (sj + 0.5) / SS) / n, n)
                    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a
            a = acc[3]
            row.append((acc[0] // a, acc[1] // a, acc[2] // a, a // (SS * SS)) if a else (0, 0, 0, 0))
        px.append(row)
    return px


def png(px):
    n = len(px)
    raw = b"".join(b"\0" + bytes(c for p in row for c in p) for row in px)
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def dib(px):
    n = len(px)
    head = struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    xor = b"".join(bytes((b, g, r, a)) for row in reversed(px) for (r, g, b, a) in row)
    mask = b"\0" * (((n + 31) // 32) * 4 * n)          # alpha đã đủ, mặt nạ AND để trống
    return head + xor + mask


def main():
    images = [(n, png(render(n)) if n >= 256 else dib(render(n))) for n in SIZES]
    out = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    for n, data in images:
        out += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    out += b"".join(data for _n, data in images)
    with open(OUT, "wb") as f:
        f.write(out)
    print(os.path.normpath(OUT), len(out), "bytes")


if __name__ == "__main__":
    main()
