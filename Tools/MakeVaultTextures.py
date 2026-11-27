"""Procedural, tileable surface textures for the vault (no downloads, numpy + PIL only).

For each surface it writes two linear 1024x1024 PNGs to Content/Art/VaultStartScreen/Textures:
  T_<Name>_M : R albedo variation, G roughness variation, B grime / cavity (no alpha:
               importers zero the colour under fully transparent pixels)
  T_<Name>_N : tangent-space normal (RGB = n * 0.5 + 0.5), derived from height

Run:  python3 Tools/MakeVaultTextures.py
"""
import os

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "Art", "VaultStartScreen", "Textures")
S = 1024
rng = np.random.default_rng(11)

fy = np.fft.fftfreq(S)[:, None]
fx = np.fft.fftfreq(S)[None, :]


def noise(sigma_x, sigma_y=None):
    """Tileable gaussian-filtered noise (FFT, so it wraps), normalised to 0..1."""
    sigma_y = sigma_x if sigma_y is None else sigma_y
    white = rng.standard_normal((S, S))
    kernel = np.exp(-2 * (np.pi ** 2) * ((fx * sigma_x) ** 2 + (fy * sigma_y) ** 2))
    n = np.real(np.fft.ifft2(np.fft.fft2(white) * kernel))
    return (n - n.min()) / (n.max() - n.min() + 1e-9)


def fbm(base, octaves=5, aniso=1.0):
    out, amp, total = np.zeros((S, S)), 1.0, 0.0
    for o in range(octaves):
        s = base / (2 ** o)
        out += amp * noise(s * aniso, s)
        total += amp
        amp *= 0.55
    return out / total


def scratches(count, min_len, max_len, width=(1, 2), angle=(-0.5, 0.5), value=255):
    """Random straight scratches drawn with wrap-around so the tile stays seamless."""
    img = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(img)
    for _ in range(count):
        x, y = rng.uniform(0, S, 2)
        a = rng.uniform(*angle)
        ln = rng.uniform(min_len, max_len)
        w = int(rng.integers(width[0], width[1] + 1))
        v = int(rng.uniform(0.35, 1.0) * value)
        for ox in (-S, 0, S):
            for oy in (-S, 0, S):
                d.line((x + ox, y + oy, x + ox + np.cos(a) * ln, y + oy + np.sin(a) * ln), fill=v, width=w)
    return np.asarray(img, dtype=np.float64) / 255.0


def spots(count, rmin, rmax):
    img = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(img)
    for _ in range(count):
        x, y = rng.uniform(0, S, 2)
        r = rng.uniform(rmin, rmax)
        for ox in (-S, 0, S):
            for oy in (-S, 0, S):
                d.ellipse((x + ox - r, y + oy - r, x + ox + r, y + oy + r), fill=int(rng.uniform(120, 255)))
    return np.asarray(img, dtype=np.float64) / 255.0


def smooth(a, sigma):
    kernel = np.exp(-2 * (np.pi ** 2) * ((fx * sigma) ** 2 + (fy * sigma) ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a) * kernel))


def normal_from_height(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.stack([-dx, -dy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def save(name, r, g, b, a, normal_strength):
    os.makedirs(OUT, exist_ok=True)
    packed = np.stack([r, g, a], -1)
    Image.fromarray((np.clip(packed, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, "T_%s_M.png" % name))
    n = normal_from_height(b, normal_strength)
    Image.fromarray((np.clip(n, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, "T_%s_N.png" % name))
    print("wrote", name)


def brushed_steel():
    streaks = noise(60, 0.6) * 0.6 + noise(220, 1.2) * 0.4       # long horizontal grain
    smudge = fbm(90)                                               # handling marks
    scr = scratches(140, 20, 160, (1, 1), (-0.35, 0.35))
    grime = np.clip((fbm(120) - 0.5) * 2.4, 0, 1)
    albedo = 0.5 + (streaks - 0.5) * 0.35 + (smudge - 0.5) * 0.25 + scr * 0.25
    rough = 0.45 + (streaks - 0.5) * 0.5 + (smudge - 0.5) * 0.6 - scr * 0.25 + grime * 0.25
    height = streaks * 0.6 - scr * 0.5 + noise(2) * 0.08
    save("BrushedSteel", albedo, rough, height, np.clip(grime * 0.8 + scr * 0.2, 0, 1), 3.0)


def machined_steel():
    grain = noise(30, 0.5)
    wear = fbm(70)
    scr = scratches(220, 10, 90, (1, 2), (-np.pi, np.pi))
    pits = spots(260, 0.8, 2.2)
    grime = np.clip((fbm(80) - 0.45) * 2.2, 0, 1)
    albedo = 0.5 + (grain - 0.5) * 0.2 + (wear - 0.5) * 0.3 + scr * 0.35 - pits * 0.3
    rough = 0.45 + (wear - 0.5) * 0.7 - scr * 0.3 + pits * 0.3 + grime * 0.2
    height = grain * 0.3 - scr * 0.6 - pits * 0.7
    save("MachinedSteel", albedo, rough, height, np.clip(grime + pits * 0.5, 0, 1), 4.0)


def powder_coat():
    orange_peel = noise(3.5)                                       # fine bumpy coating
    mottle = fbm(140)
    chips = np.clip(spots(70, 1.5, 6.0) * (fbm(60) > 0.55), 0, 1)
    scr = scratches(70, 15, 120, (1, 2), (-np.pi, np.pi))
    grime = np.clip((fbm(160) - 0.45) * 2.0, 0, 1)
    albedo = 0.5 + (mottle - 0.5) * 0.3 + chips * 0.5 + scr * 0.4
    rough = 0.5 + (orange_peel - 0.5) * 0.25 + (mottle - 0.5) * 0.3 - chips * 0.3 + grime * 0.3
    height = orange_peel * 0.5 - chips * 0.6 - scr * 0.4
    save("PowderCoat", albedo, rough, height, grime, 3.5)


def painted_plate():
    mottle = fbm(180)
    drips = noise(1.5, 90) * 0.5 + 0.25                                         # vertical streaking
    scr = scratches(60, 20, 140, (1, 2), (-np.pi, np.pi))
    rust = np.clip((fbm(50) - 0.62) * 4.0, 0, 1)
    grime = np.clip((fbm(140) - 0.4) * 1.8 + (drips - 0.5) * 0.8, 0, 1)
    albedo = 0.5 + (mottle - 0.5) * 0.35 + (drips - 0.5) * 0.25 + scr * 0.4 - rust * 0.2
    rough = 0.55 + (mottle - 0.5) * 0.3 + grime * 0.25 - scr * 0.2 + rust * 0.3
    height = noise(4) * 0.3 - scr * 0.5 + rust * 0.4
    save("PaintedPlate", albedo, rough, height, np.clip(grime + rust * 0.5, 0, 1), 3.0)


def concrete():
    base = fbm(160, 6)
    pores = spots(1800, 0.6, 2.5)
    stains = np.clip((fbm(220) - 0.45) * 2.0, 0, 1)
    cracks = smooth(scratches(14, 80, 300, (1, 2), (-np.pi, np.pi)), 0.6)
    cracks = cracks / (cracks.max() + 1e-9)
    albedo = 0.5 + (base - 0.5) * 0.6 - pores * 0.35 - stains * 0.3 - cracks * 0.4
    rough = 0.6 + (base - 0.5) * 0.4 + pores * 0.3 - stains * 0.25
    height = base * 0.8 - pores * 0.8 - cracks * 0.8 + noise(1.5) * 0.15
    save("Concrete", albedo, rough, height, np.clip(stains + pores * 0.4 + cracks * 0.6, 0, 1), 5.0)


if __name__ == "__main__":
    brushed_steel()
    machined_steel()
    powder_coat()
    painted_plate()
    concrete()
