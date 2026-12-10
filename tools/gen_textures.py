"""
Procedural texture generator for the Cyberpunk City project.

Generates every texture used by the scene (power-of-two PNG files) into ../textures.
Run once:  python gen_textures.py
Requires: Pillow, numpy
"""
import os
import random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "textures")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(2077)
random.seed(7)


def save(img, name):
    img.save(os.path.join(OUT, name))
    print("wrote", name)


def value_noise(size, cells, seed):
    """Tileable value noise in [0,1]."""
    r = np.random.default_rng(seed)
    grid = r.random((cells, cells))
    x = np.linspace(0, cells, size, endpoint=False)
    xi = np.floor(x).astype(int)
    xf = x - xi
    xf = xf * xf * (3 - 2 * xf)
    x0, x1 = xi % cells, (xi + 1) % cells
    a = grid[np.ix_(x0, x0)]
    b = grid[np.ix_(x0, x1)]
    c = grid[np.ix_(x1, x0)]
    d = grid[np.ix_(x1, x1)]
    fy = xf[:, None]
    fx = xf[None, :]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(size, seed, octaves=5, base=4):
    out = np.zeros((size, size))
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        out += amp * value_noise(size, base * 2 ** o, seed + o)
        tot += amp
        amp *= 0.5
    return out / tot


def to_img(arr):
    return Image.fromarray(np.clip(arr * 255, 0, 255).astype(np.uint8))


# ---------------------------------------------------------------- asphalt
S = 512
n = fbm(S, 1, 6, 8)
grain = rng.random((S, S))
base = 0.10 + 0.08 * n + 0.05 * grain
rgb = np.stack([base, base, base * 1.08], -1)
save(to_img(rgb), "asphalt_diff.png")
# specular: puddles (low-frequency blobs) are very shiny
puddle = fbm(S, 99, 3, 3)
puddle = np.clip((puddle - 0.52) * 6, 0, 1)
spec = 0.15 + 0.85 * puddle
save(to_img(np.stack([spec] * 3, -1)), "asphalt_spec.png")

# ---------------------------------------------------------------- sidewalk tiles
n = fbm(S, 5, 5, 8)
tile = 0.17 + 0.08 * n + 0.03 * rng.random((S, S))
img = to_img(np.stack([tile, tile * 0.98, tile * 1.02], -1))
d = ImageDraw.Draw(img)
for i in range(0, S + 1, 128):
    d.line([(i, 0), (i, S)], fill=(40, 40, 44), width=4)
    d.line([(0, i), (S, i)], fill=(40, 40, 44), width=4)
save(img, "sidewalk_diff.png")
save(to_img(np.stack([0.25 + 0.2 * n] * 3, -1)), "sidewalk_spec.png")

# ---------------------------------------------------------------- facades
palettes = [
    ((28, 30, 40), [(255, 190, 110), (120, 230, 255), (255, 90, 200)]),
    ((38, 30, 46), [(255, 80, 160), (255, 220, 150), (90, 255, 220)]),
    ((24, 34, 38), [(110, 200, 255), (200, 255, 255), (255, 170, 80)]),
]
for idx, (wall, lights) in enumerate(palettes):
    n = fbm(S, 20 + idx, 5, 4)
    w = np.array(wall) / 255.0
    diff = np.clip(w[None, None, :] * (0.8 + 0.4 * n[..., None]), 0, 1)
    dimg = to_img(diff)
    eimg = Image.new("RGB", (S, S), (0, 0, 0))
    simg = Image.new("RGB", (S, S), (25, 25, 25))
    dd, de, ds = ImageDraw.Draw(dimg), ImageDraw.Draw(eimg), ImageDraw.Draw(simg)
    floors, cols = 5, (6 if idx != 1 else 10)
    fh, cw = S // floors, S // cols
    # floor slabs
    for f in range(floors):
        y = f * fh
        dd.rectangle([0, y, S, y + 10], fill=tuple(int(c * 0.6) for c in wall))
    for f in range(floors):
        for c in range(cols):
            x0, y0 = c * cw + 7, f * fh + 18
            x1, y1 = (c + 1) * cw - 7, (f + 1) * fh - 8
            lit = random.random() < 0.33
            glass = (14, 18, 26)
            dd.rectangle([x0, y0, x1, y1], fill=glass)
            ds.rectangle([x0, y0, x1, y1], fill=(230, 230, 230))
            if lit:
                col = random.choice(lights)
                k = random.uniform(0.25, 0.8)
                col = tuple(int(v * k) for v in col)
                de.rectangle([x0, y0, x1, y1], fill=col)
                # blinds / silhouettes
                for b in range(y0, y1, 9):
                    if random.random() < 0.5:
                        de.line([(x0, b), (x1, b)], fill=tuple(int(v * 0.6) for v in col), width=3)
            # window frame
            dd.rectangle([x0, y0, x1, y1], outline=tuple(int(c * 1.6) for c in wall), width=3)
    # vertical pillars
    for c in range(cols + 1):
        dd.rectangle([c * cw - 4, 0, c * cw + 4, S], fill=tuple(int(v * 0.75) for v in wall))
    # top-left 8x8 block must be plain wall (used for roofs)
    dd.rectangle([0, 0, 8, 8], fill=tuple(int(v * 0.8) for v in wall))
    de.rectangle([0, 0, 8, 8], fill=(0, 0, 0))
    ds.rectangle([0, 0, 8, 8], fill=(20, 20, 20))
    eimg = eimg.filter(ImageFilter.GaussianBlur(1.2))
    save(dimg, f"facade{idx}_diff.png")
    save(eimg, f"facade{idx}_emit.png")
    save(simg, f"facade{idx}_spec.png")

# ---------------------------------------------------------------- metal panels
n = fbm(S, 40, 5, 8)
m = 0.45 + 0.2 * n
img = to_img(np.stack([m * 0.9, m * 0.92, m], -1))
d = ImageDraw.Draw(img)
for i in range(0, S, 128):
    d.line([(i, 0), (i, S)], fill=(50, 52, 58), width=3)
    d.line([(0, i), (S, i)], fill=(50, 52, 58), width=3)
    for j in range(0, S, 128):
        for (ox, oy) in [(10, 10), (118, 10), (10, 118), (118, 118)]:
            d.ellipse([i + ox - 3, j + oy - 3, i + ox + 3, j + oy + 3], fill=(90, 92, 98))
save(img, "metal_diff.png")
save(to_img(np.stack([0.5 + 0.4 * n] * 3, -1)), "metal_spec.png")

# ---------------------------------------------------------------- crate
img = Image.new("RGB", (256, 256), (60, 58, 50))
d = ImageDraw.Draw(img)
n = fbm(256, 60, 4, 4)
arr = np.array(img).astype(float) / 255.0 * (0.8 + 0.4 * n[..., None])
img = to_img(arr)
d = ImageDraw.Draw(img)
d.rectangle([0, 0, 255, 255], outline=(200, 160, 20), width=14)
for k in range(-256, 256, 36):
    d.line([(k, 0), (k + 256, 256)], fill=(30, 28, 24), width=6)
d.rectangle([60, 100, 196, 156], fill=(30, 30, 30))
try:
    f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 34)
except OSError:
    f = ImageFont.load_default()
d.text((72, 108), "C-77", fill=(230, 190, 40), font=f)
save(img, "crate_diff.png")

# ---------------------------------------------------------------- road line (alpha)
img = Image.new("RGBA", (64, 256), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rectangle([20, 0, 44, 150], fill=(230, 200, 60, 255))
save(img, "roadline_diff.png")

# ---------------------------------------------------------------- neon signs
font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
signs = [
    ("NOODLES", (255, 40, 160)),
    ("CYBER", (0, 240, 255)),
    ("OPEN 24H", (255, 200, 40)),
    ("HOTEL", (170, 60, 255)),
    ("DATA", (60, 255, 120)),
    ("NEON", (255, 70, 60)),
]
for i, (text, col) in enumerate(signs):
    W, H = 512, 128
    glow = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(glow)
    size = 84
    font = ImageFont.truetype(font_path, size)
    while d.textlength(text, font=font) > W - 60:
        size -= 4
        font = ImageFont.truetype(font_path, size)
    tw = d.textlength(text, font=font)
    pos = ((W - tw) / 2, (H - size) / 2 - 8)
    d.rounded_rectangle([6, 6, W - 7, H - 7], radius=18, outline=col, width=6)
    d.text(pos, text, fill=col, font=font)
    blur = glow.filter(ImageFilter.GaussianBlur(9))
    core = Image.new("RGB", (W, H), (0, 0, 0))
    dc = ImageDraw.Draw(core)
    dc.rounded_rectangle([6, 6, W - 7, H - 7], radius=18, outline=tuple(min(255, c + 120) for c in col), width=3)
    dc.text(pos, text, fill=tuple(min(255, c + 150) for c in col), font=font)
    out = np.clip(np.array(blur, float) * 1.4 + np.array(glow, float) * 0.7 + np.array(core, float), 0, 255)
    save(Image.fromarray(out.astype(np.uint8)), f"sign{i}_emit.png")

# ---------------------------------------------------------------- white / black helpers
save(Image.new("RGB", (4, 4), (255, 255, 255)), "white.png")
save(Image.new("RGB", (4, 4), (0, 0, 0)), "black.png")

# ---------------------------------------------------------------- carbon fibre glove (first person hands)
S = 256
yy, xx = np.mgrid[0:S, 0:S]
cell = 16
cx, cy = (xx // cell), (yy // cell)
fx, fy = (xx % cell) / cell, (yy % cell) / cell
weave = np.where((cx + cy) % 2 == 0, np.sin(fx * np.pi), np.sin(fy * np.pi))   # twill weave
n = fbm(S, 41, 4, 4)
val = 0.05 + 0.07 * weave + 0.03 * n
save(to_img(np.stack([val * 0.95, val, val * 1.15], -1)), "carbon_diff.png")
save(to_img(np.stack([0.35 + 0.6 * weave] * 3, -1)), "carbon_spec.png")

# ---------------------------------------------------------------- wrist computer screen (holographic UI)
W = 256
img = Image.new("RGB", (W, W), (0, 0, 0))
d = ImageDraw.Draw(img)
cyan = (40, 230, 255)
mag = (255, 50, 190)
d.rounded_rectangle([6, 6, W - 7, W - 7], radius=14, outline=cyan, width=4)
d.arc([28, 40, 128, 140], 135, 405, fill=(20, 70, 90), width=10)
d.arc([28, 40, 128, 140], 135, 330, fill=cyan, width=10)
small = ImageFont.truetype(font_path, 22)
big = ImageFont.truetype(font_path, 34)
d.text((52, 72), "87", fill=(230, 255, 255), font=big)
d.text((140, 30), "NR-OS", fill=mag, font=small)
d.text((140, 58), "v7.4", fill=cyan, font=small)
for i, h in enumerate([30, 55, 22, 70, 45, 60, 35]):          # heart rate / signal bars
    d.rectangle([140 + i * 14, 140 - h, 149 + i * 14, 140], fill=cyan if i % 3 else mag)
pts = [(20 + i * 7, 200 + 18 * np.sin(i * 0.9) * (1 if i % 5 else 2.2)) for i in range(32)]
d.line(pts, fill=mag, width=3)                                # ECG line
d.text((24, 222), "SYNC 100%", fill=cyan, font=ImageFont.truetype(font_path, 16))
glow = img.filter(ImageFilter.GaussianBlur(4))
out = np.clip(np.array(glow, float) * 1.2 + np.array(img, float), 0, 255)
save(Image.fromarray(out.astype(np.uint8)), "wristui_emit.png")
