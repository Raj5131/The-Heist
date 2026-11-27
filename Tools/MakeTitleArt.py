"""Render the grunge "THE HEIST" title logo used on the start screen.

White, heavy italic lettering with speed streaks, slash cuts and ink splatter,
on a transparent background. Output: Content/Art/UI/T_HeistTitle.png

Run:  python3 Tools/MakeTitleArt.py
"""
import math
import os
import random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "Art", "UI", "T_HeistTitle.png")
FONT = "/Users/Shared/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/Roboto-BlackItalic.ttf"

W, H = 2400, 760
rng = random.Random(7)


def lettering():
    """Big slanted text mask, sheared further for a fast, aggressive lean."""
    font = ImageFont.truetype(FONT, 330)
    text = "THE HEIST"
    probe = ImageDraw.Draw(Image.new("L", (1, 1)))
    l, t, r, b = probe.textbbox((0, 0), text, font=font)
    tw, th = r - l, b - t
    pad = 200
    m = Image.new("L", (tw + pad * 2, th + pad * 2), 0)
    ImageDraw.Draw(m).text((pad - l, pad - t), text, font=font, fill=255)
    shear = 0.16
    m = m.transform(m.size, Image.AFFINE, (1, shear, -shear * m.size[1] * 0.5, 0, 1, 0), Image.BICUBIC)
    canvas = Image.new("L", (W, H), 0)
    canvas.paste(m, ((W - m.size[0]) // 2, (H - m.size[1]) // 2))
    return canvas


def tapered_line(draw, x0, y, length, thick, fill, direction=1):
    """A streak that tapers to a point, like motion blur trails."""
    x1 = x0 + direction * length
    draw.polygon([(x0, y - thick / 2), (x0, y + thick / 2), (x1, y)], fill=fill)


def main():
    text = lettering()
    bbox = text.getbbox()
    tx0, ty0, tx1, ty1 = bbox

    # Grunge erosion: speckled holes and scratch cuts through the letters.
    erode = Image.new("L", (W, H), 0)
    ed = ImageDraw.Draw(erode)
    for _ in range(650):
        x, y = rng.uniform(tx0, tx1), rng.uniform(ty0, ty1)
        r = rng.choice([1, 1, 1, 2, 2, 3])
        ed.ellipse((x - r, y - r, x + r, y + r), fill=255)
    for _ in range(16):  # thin diagonal scratches
        x, y = rng.uniform(tx0, tx1), rng.uniform(ty0, ty1)
        ang = math.radians(rng.uniform(-38, -22))
        ln = rng.uniform(60, 260)
        ed.line((x, y, x + math.cos(ang) * ln, y + math.sin(ang) * ln), fill=255, width=rng.choice([2, 3, 4]))
    # Two bold slash cuts across the whole word.
    for cx, w in ((0.34, 20), (0.66, 13)):
        x = tx0 + (tx1 - tx0) * cx
        ed.line((x - 150, ty1 + 40, x + 170, ty0 - 40), fill=255, width=w)
    erode = erode.filter(ImageFilter.GaussianBlur(0.6))
    alpha = ImageChops.subtract(text, erode)

    # Speed streaks trailing off both sides plus a few crossing the letters.
    streaks = Image.new("L", (W, H), 0)
    sd = ImageDraw.Draw(streaks)
    for _ in range(26):
        y = rng.uniform(ty0 + 30, ty1 - 20)
        tapered_line(sd, tx0 + rng.uniform(20, 160), y, rng.uniform(160, 520), rng.uniform(3, 11), 255, -1)
    for _ in range(26):
        y = rng.uniform(ty0 + 20, ty1 - 30)
        tapered_line(sd, tx1 - rng.uniform(20, 160), y, rng.uniform(160, 520), rng.uniform(3, 11), 255, 1)
    for _ in range(10):
        y = rng.uniform(ty0, ty1)
        x = rng.uniform(tx0, tx1 - 400)
        tapered_line(sd, x, y, rng.uniform(250, 600), rng.uniform(2, 5), 200, 1)
    alpha = ImageChops.lighter(alpha, streaks)

    # Ink splatter around the word, denser near the middle.
    splat = Image.new("L", (W, H), 0)
    pd = ImageDraw.Draw(splat)
    cx, cy = (tx0 + tx1) / 2, (ty0 + ty1) / 2
    for _ in range(320):
        x = rng.gauss(cx, (tx1 - tx0) * 0.26)
        y = rng.gauss(cy, (ty1 - ty0) * 0.42)
        r = abs(rng.gauss(0, 1.6)) + 0.5
        pd.ellipse((x - r, y - r, x + r, y + r), fill=rng.randint(120, 255))
    alpha = ImageChops.lighter(alpha, splat)

    # Off-white lettering with a faint warm tint, like worn paint.
    rgb = Image.new("RGB", (W, H), (244, 240, 232))
    out = Image.merge("RGBA", (*rgb.split(), alpha))
    out = out.crop(out.getbbox())
    # Fit into an exact 2048x512 power-of-two canvas so Unreal never resamples it
    # (the start screen lays the logo out at a fixed 4:1 aspect).
    scale = min(2048 / out.size[0], 512 / out.size[1])
    out = out.resize((round(out.size[0] * scale), round(out.size[1] * scale)), Image.LANCZOS)
    canvas = Image.new("RGBA", (2048, 512), (0, 0, 0, 0))
    canvas.paste(out, ((2048 - out.size[0]) // 2, (512 - out.size[1]) // 2))
    out = canvas
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    out.save(OUT)
    print("Wrote", os.path.abspath(OUT), out.size)


if __name__ == "__main__":
    main()
