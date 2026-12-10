#!/usr/bin/env python3
import json
import shutil
import os
import sys

try:
    import numpy as np
    from PIL import Image, ImageFilter
except ImportError:
    sys.exit("Needs Pillow and NumPy: pip install pillow numpy\n"
             "Precisa de Pillow e NumPy: pip install pillow numpy")

HERE = os.path.dirname(os.path.abspath(__file__))
HD_ID = "forbidden-memories-hd"
HAND = "screen-duel-normal-p0-c2-8-pb83%s00.png"

def find_pack(argument):
    if argument:
        for textures in (os.path.join(argument, "textures"), argument):
            if os.path.isfile(os.path.join(textures, "frame-r8-c0.png")):
                return textures
        return None
    mods = os.path.dirname(HERE)
    for name in sorted(os.listdir(mods)):
        folder = os.path.join(mods, name)
        try:
            with open(os.path.join(folder, "mod.json"), encoding="utf-8") as handle:
                if json.load(handle).get("id") != HD_ID:
                    continue
        except (OSError, ValueError):
            continue
        textures = os.path.join(folder, "textures")
        if os.path.isfile(os.path.join(textures, "frame-r8-c0.png")):
            return textures
    return None

def hsv(a):
    a = a[..., :3].astype(np.float32) / 255
    mx, mn = a.max(-1), a.min(-1)
    c = mx - mn
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    h = np.zeros_like(mx)
    m = c > 1e-6
    rm = m & (mx == r)
    gm = m & (mx == g) & ~rm
    bm = m & ~rm & ~gm
    h[rm] = ((g - b)[rm] / c[rm]) % 6
    h[gm] = ((b - r)[gm] / c[gm]) + 2
    h[bm] = ((r - g)[bm] / c[bm]) + 4
    h *= 60
    s = np.where(mx > 0, c / np.maximum(mx, 1e-6), 0)
    return h, s, mx

def rgb(h, s, v):
    h = (h % 360) / 60
    i = np.floor(h).astype(int) % 6
    f = h - np.floor(h)
    p, q, t = v * (1 - s), v * (1 - s * f), v * (1 - s * (1 - f))
    r = np.choose(i, [v, q, p, p, t, v])
    g = np.choose(i, [t, v, v, q, p, p])
    b = np.choose(i, [p, p, t, v, v, q])
    return np.stack([r, g, b], -1)

def load(path):
    return np.array(Image.open(path).convert("RGBA"))

class Colour:

    def __init__(self, yellow, target, hue_range, linear_hue, rows=(0, 500)):
        hy, sy, vy = hsv(yellow)
        ht, st, vt = hsv(target)
        top = np.zeros(hy.shape, bool)
        top[rows[0]:rows[1]] = True
        mask = top & (hy > 38) & (hy < 65) & (sy > 0.3) & (ht > hue_range[0]) & (ht < hue_range[1]) & (yellow[..., 3] > 128)
        self.linear_hue = linear_hue
        if linear_hue:
            fit = lambda a, b: np.linalg.lstsq(np.stack([a[mask], np.ones(mask.sum())], 1), b[mask], rcond=None)[0]
            self.kh, self.ks, self.kv = fit(hy, ht), fit(sy, st), fit(vy, vt)
        else:
            def match(a, b):
                k = min(max(np.std(b[mask]) / np.std(a[mask]), 0.85), 1.15)
                return np.array([k, np.median(b[mask]) - k * np.median(a[mask])])
            self.hue = float(np.median(ht[mask]))
            self.ks, self.kv = match(sy, st), match(vy, vt)

    def apply(self, source, other, erode, low_hue):
        a, o = load(source), load(other)
        d = np.abs(a[..., :3].astype(int) - o[..., :3].astype(int)).sum(-1)
        m = Image.fromarray((np.clip((d - 20) / 40, 0, 1) * 255).astype(np.uint8))
        m = m.filter(ImageFilter.MinFilter(erode)).filter(ImageFilter.MaxFilter(erode + 2)).filter(ImageFilter.GaussianBlur(1.5))
        m = np.array(m) / 255.0
        h, s, v = hsv(a)
        w = m * np.clip((s - 0.05) / 0.07, 0, 1) * np.clip((h - low_hue) / 5, 0, 1) * np.clip((80 - h) / 10, 0, 1)
        if self.linear_hue:
            nh = self.kh[0] * h + self.kh[1]
            ns = np.clip(self.ks[0] * s + self.ks[1], 0, 1)
        else:
            nh = self.hue + (h - 48) * 0.5
            ns = np.clip(np.maximum(self.ks[0] * s + self.ks[1], 0.8 * s), 0, 1)
        nv = np.clip(self.kv[0] * v + self.kv[1], 0, 1)
        new = rgb(nh, ns, nv) * 255
        out = a.astype(np.float32)
        out[..., :3] = a[..., :3] * (1 - w[..., None]) + new * w[..., None]
        return Image.fromarray(np.clip(out + 0.5, 0, 255).astype(np.uint8), "RGBA")

SEAM_TOP = 1020
SEAM_BAND = 24

def _seam_strip(top_path, foot_path):
    top = load(top_path).astype(np.float32)
    top[SEAM_TOP:] = top[SEAM_TOP - 1]
    foot = load(foot_path).astype(np.float32)
    n = SEAM_BAND * 2
    strip = np.concatenate([top[SEAM_TOP - n:SEAM_TOP], foot[:n]], 0)
    acc = np.zeros_like(strip)
    radius = 10
    for d in range(-radius, radius + 1):
        acc += np.roll(strip, d, axis=0)
    blurred = acc / (2 * radius + 1)
    y = np.arange(2 * n) - (n - 0.5)
    w = np.clip(1 - np.abs(y) / SEAM_BAND, 0, 1) ** 1.5
    w = w[:, None, None]
    out = strip.copy()
    out[..., :3] = (1 - w[..., 0:1]) * strip[..., :3] + w[..., 0:1] * blurred[..., :3]
    return top, foot, out, n

def seam_top(top_path, foot_path):
    top, foot, strip, n = _seam_strip(top_path, foot_path)
    top[SEAM_TOP - n:SEAM_TOP] = strip[:n]
    top[SEAM_TOP:] = strip[n - 1]
    return Image.fromarray(np.clip(top + 0.5, 0, 255).astype(np.uint8), "RGBA")

def seam_foot(foot_path, top_path):
    top, foot, strip, n = _seam_strip(top_path, foot_path)
    foot[:n] = strip[n:]
    return Image.fromarray(np.clip(foot + 0.5, 0, 255).astype(np.uint8), "RGBA")

def main():
    pack = find_pack(sys.argv[1] if len(sys.argv) > 1 else None)
    if not pack:
        sys.exit("Could not find the Forbidden Memories HD pack next to this mod; pass its folder.\n"
                 "Não achei o pack Forbidden Memories HD ao lado deste mod; passe a pasta dele.")
    P = lambda name: os.path.join(pack, name)
    needed = ["frame-r8-c0.png", "frame-r8-c1.png", "frame-r11-c0.png", "frame-r11-c1.png",
              "frame-r12-c0.png", "frame-r12-c1.png", "frame-r13-c0.png", "frame-r9-c0.png", "frame-r10-c0.png",
              "frame-r10-c1.png", "back-password-r8.png",
              HAND % "2", HAND % "4", HAND % "8", HAND % "a", HAND % "c"]
    missing = [n for n in needed if not os.path.isfile(P(n))]
    if missing:
        sys.exit("The HD pack is missing: " + ", ".join(missing))
    out = os.path.join(HERE, "textures")
    os.makedirs(out, exist_ok=True)
    print("HD pack:", pack)

    yellow = load(P("frame-r8-c0.png"))
    blue = Colour(yellow, load(P("frame-r11-c0.png")), (190, 240), True)
    purple = Colour(yellow, load(P("frame-r12-c0.png")), (240, 300), False)
    orange = Colour(yellow, load(P("frame-r13-c0.png")), (10, 40), False)
    green = Colour(yellow, load(P("frame-r9-c0.png")), (90, 170), False)
    hand = load(P(HAND % "2"))
    rows = (500, 1024)
    blue_hand = Colour(hand, load(P(HAND % "8")), (190, 250), False, rows)
    purple_hand = Colour(hand, load(P(HAND % "a")), (240, 300), False, rows)
    orange_hand = Colour(hand, load(P(HAND % "c")), (10, 40), False, rows)
    green_hand = Colour(hand, load(P(HAND % "4")), (90, 170), False, rows)
    jobs = [
        (blue, "frame-r8-c0.png", "frame-r12-c0.png", "blue-frame-c0.png", 7, 33),
        (blue, "frame-r8-c1.png", "frame-r12-c1.png", "blue-frame-c1.png", 7, 33),
        (blue_hand, HAND % "2", HAND % "a", "blue-hand.png", 3, 18),
        (purple, "frame-r8-c0.png", "frame-r11-c0.png", "purple-frame-c0.png", 7, 37),
        (purple, "frame-r8-c1.png", "frame-r11-c1.png", "purple-frame-c1.png", 7, 37),
        (purple_hand, HAND % "2", HAND % "8", "purple-hand.png", 3, 18),
        (orange, "frame-r8-c0.png", "frame-r11-c0.png", "orange-frame-c0.png", 7, 37),
        (orange, "frame-r8-c1.png", "frame-r11-c1.png", "orange-frame-c1.png", 7, 37),
        (orange_hand, HAND % "2", HAND % "8", "orange-hand.png", 3, 18),
        (green_hand, HAND % "2", HAND % "8", "green-hand.png", 3, 18),
    ]
    for colour, source, other, name, erode, low in jobs:
        colour.apply(P(source), P(other), erode, low).save(os.path.join(out, name), optimize=True)
        print("  wrote textures/" + name)
    foot = seam_foot(P("back-password-r8.png"), P("frame-r8-c1.png"))
    foot.save(os.path.join(out, "seamless-back.png"), optimize=True)
    print("  wrote textures/seamless-back.png")
    for screen in ("library", "deck", "password"):
        foot.save(os.path.join(out, "blue-back-%s.png" % screen), optimize=True)
    for name in ("blue", "purple", "orange"):
        path = os.path.join(out, name + "-frame-c1.png")
        seam_top(path, P("back-password-r8.png")).save(path, optimize=True)
    for row in (8, 9, 10, 11):
        seam_top(P("frame-r%d-c1.png" % row), P("back-password-r8.png")).save(
            os.path.join(out, "seam-r%d-c1.png" % row), optimize=True)
        print("  wrote textures/seam-r%d-c1.png" % row)
    def blues(img):
        return ((img[..., 3] > 128) & (img[..., 2] > img[..., 0] + 80) &
                (img[..., 2] > img[..., 1] + 30) & (img[..., 0] < 120))
    pack0 = load(P("frame-r11-c0.png")).astype(np.float32)
    mine0 = load(os.path.join(out, "blue-frame-c0.png")).astype(np.float32)
    h = mine0.shape[0]
    a, b, cut = h // 8, h // 2, h * 3 // 4
    src, dst = blues(mine0[a:b]), blues(pack0[a:b])
    q = np.linspace(0, 100, 101)
    xs = [np.percentile(mine0[a:b, :, ch][src], q) for ch in range(3)]
    ys = [np.percentile(pack0[a:b, :, ch][dst], q) for ch in range(3)]

    def to_pack(img):
        out_img = img.copy()
        m = blues(img)
        for ch in range(3):
            out_img[..., ch][m] = np.interp(img[..., ch][m], xs[ch], ys[ch])
        return out_img

    shutil.copyfile(os.path.join(out, "seam-r11-c1.png"), os.path.join(out, "ritual-frame-c1.png"))
    print("  wrote textures/ritual-frame-c1.png")
    mapped = to_pack(mine0)
    sheet = pack0.copy()
    lo, hi = h // 2, cut
    sheet[lo:hi] = mapped[lo:hi]
    fade = h // 32
    for i in range(fade):
        y = lo - fade + i
        t = (i + 0.5) / fade
        sheet[y, :, :3] = pack0[y, :, :3] * (1 - t) + mapped[y, :, :3] * t
    Image.fromarray(np.clip(sheet + 0.5, 0, 255).astype(np.uint8), "RGBA").save(
        os.path.join(out, "ritual-frame-c0.png"), optimize=True)
    print("  wrote textures/ritual-frame-c0.png")
    pink = Colour(yellow, load(P("frame-r10-c0.png")), (300, 360), False)
    trap0 = load(P("frame-r10-c0.png")).astype(np.float32)
    mine = np.array(pink.apply(P("frame-r8-c0.png"), P("frame-r11-c0.png"), 7, 37)).astype(np.float32)

    def pinks(img):
        return ((img[..., 3] > 128) & (img[..., 0] > img[..., 1] + 60) & (img[..., 2] > img[..., 1] + 20))
    src, dst = pinks(mine[a:b]), pinks(trap0[a:b])
    pxs = [np.percentile(mine[a:b, :, ch][src], q) for ch in range(3)]
    pys = [np.percentile(trap0[a:b, :, ch][dst], q) for ch in range(3)]
    m = pinks(mine)
    for ch in range(3):
        mine[..., ch][m] = np.interp(mine[..., ch][m], pxs[ch], pys[ch])
    sheet = trap0.copy()
    sheet[lo:hi] = mine[lo:hi]
    for i in range(fade):
        y = lo - fade + i
        t = (i + 0.5) / fade
        sheet[y, :, :3] = trap0[y, :, :3] * (1 - t) + mine[y, :, :3] * t
    Image.fromarray(np.clip(sheet + 0.5, 0, 255).astype(np.uint8), "RGBA").save(
        os.path.join(out, "trap-frame-c0.png"), optimize=True)
    print("  wrote textures/trap-frame-c0.png")
    with open(os.path.join(HERE, "hd_frames_manifest.json"), encoding="utf-8") as handle:
        manifest = json.load(handle)
    with open(os.path.join(out, "manifest.json"), "w", encoding="utf-8") as handle:
        json.dump(manifest, handle, indent=1)
    for name in sorted(os.listdir(HERE)):
        if name.startswith("mod") and name.endswith(".json"):
            path = os.path.join(HERE, name)
            with open(path, encoding="utf-8") as handle:
                mod = json.load(handle)
            mod["textures"] = "textures"
            with open(path, "w", encoding="utf-8") as handle:
                json.dump(mod, handle, indent=4, ensure_ascii=False)
            print("  enabled the HD pictures in " + name)
    print("Done. Restart the game.\n"
          "Pronto. Reinicie o jogo.")

if __name__ == "__main__":
    main()
