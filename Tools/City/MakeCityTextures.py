"""Procedural textures for Port Alamar (no downloads: numpy + PIL only).

Tileable surface sets (1024x1024 unless noted), written to ArtSource/City/Textures:
  T_<Name>_C : sRGB base colour (pattern/colour; the material multiplies a Tint on top)
  T_<Name>_M : linear masks  R albedo variation, G roughness, B cavity / grime
  T_<Name>_N : tangent-space normal from a height field
Graphics (sRGB, UV 0-1, alpha where needed): signs, posters, screens, mural, palm frond.

Texture budget: every surface tiles, so one 1024 set covers any wall size; graphics
are 512-2048 wide. Unreal compresses them (BC1/BC5/BC7) and streams mips.

Run:  python3 Tools/City/MakeCityTextures.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.abspath(os.path.join(HERE, "..", "..", "ArtSource", "City", "Textures"))
os.makedirs(OUT, exist_ok=True)
S = 1024
rng = np.random.default_rng(1715)  # the year of the Santa Lucia fleet
FONTS = "/System/Library/Fonts/Supplemental/"

fy = np.fft.fftfreq(S)[:, None]
fx = np.fft.fftfreq(S)[None, :]


def font(name, size):
    for candidate in (FONTS + name, "/System/Library/Fonts/" + name, "/Library/Fonts/" + name):
        if os.path.exists(candidate):
            return ImageFont.truetype(candidate, size)
    return ImageFont.load_default()


def noise(sx, sy=None):
    """Tileable gaussian-filtered noise (FFT wraps), 0..1."""
    sy = sx if sy is None else sy
    white = rng.standard_normal((S, S))
    k = np.exp(-2 * (np.pi ** 2) * ((fx * sx) ** 2 + (fy * sy) ** 2))
    n = np.real(np.fft.ifft2(np.fft.fft2(white) * k))
    return (n - n.min()) / (n.max() - n.min() + 1e-9)


def fbm(base, octaves=5, aniso=1.0, gain=0.55):
    out, amp, total = np.zeros((S, S)), 1.0, 0.0
    for o in range(octaves):
        s = base / (2 ** o)
        out += amp * noise(s * aniso, s)
        total += amp
        amp *= gain
    return out / total


def norm01(a):
    return (a - a.min()) / (a.max() - a.min() + 1e-9)


def normal_from_height(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.dstack([-dx, -dy, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def save_rgb(arr, name):
    Image.fromarray((np.clip(arr, 0, 1) * 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name + ".png"))


def save_set(name, color, albedo_var, rough, cavity, height, nstrength):
    if color is not None:
        save_rgb(color, "T_%s_C" % name)
    save_rgb(np.dstack([albedo_var, rough, cavity]), "T_%s_M" % name)
    save_rgb(normal_from_height(height, nstrength), "T_%s_N" % name)
    print("set", name)


def lines_mask(period_px, width_px, axis):
    idx = np.arange(S)
    d = np.minimum(idx % period_px, period_px - idx % period_px)
    m = np.clip(1.0 - d / max(width_px, 1e-3), 0, 1)
    return np.tile(m[None, :], (S, 1)) if axis == 0 else np.tile(m[:, None], (1, S))


# ---------------------------------------------------------------- surfaces
def stucco():
    # Hand-troweled Florida stucco: soft lumps, fine sand, a few hairline cracks.
    lumps = fbm(90, 4)
    sand = noise(1.2)
    h = lumps * 0.75 + sand * 0.25
    stains = norm01(fbm(260, 3)) ** 2.5
    save_set("Stucco", None, norm01(lumps * 0.6 + stains * 0.6), norm01(sand * 0.5 + lumps * 0.5), stains, h, 3.0)


def interior_paint():
    h = noise(2.0) * 0.4 + fbm(60, 3) * 0.6
    scuff = norm01(fbm(140, 4)) ** 4
    save_set("WallPaint", None, norm01(fbm(300, 3)), norm01(noise(3) * 0.3 + scuff), scuff, h, 0.8)


def concrete():
    # Sidewalk slab: broom finish, aggregate, a tooled joint at the tile edge (1.5 m tile).
    broom = noise(0.6, 6.0)
    agg = noise(1.5) ** 3
    joint = np.maximum(lines_mask(S, 5, 0), lines_mask(S, 5, 1))
    stains = norm01(fbm(200, 4)) ** 2
    h = broom * 0.4 + agg * 0.3 - joint * 1.2 + fbm(80, 3) * 0.3
    save_set("Concrete", None, norm01(stains * 0.7 + agg * 0.3), norm01(broom * 0.4 + stains * 0.4), np.maximum(stains * 0.7, joint), h, 2.5)


def asphalt():
    """Worn city asphalt: aggregate, sun-faded patches, oil drips, a network of sealed cracks and a
    few square repair patches (tileable; the road material tiles it every 4 m)."""
    agg = noise(0.9) ** 2
    fine = noise(2.5)
    patches = norm01(fbm(300, 3)) ** 3
    oil = norm01(fbm(150, 4)) ** 6
    # Cracks: thin lines where a low-frequency field crosses its middle value (ridged noise).
    field = norm01(fbm(90, 4))
    cracks = np.clip(1.0 - np.abs(field - 0.5) * 110.0, 0.0, 1.0) * (norm01(fbm(200, 3)) > 0.58) * 0.8
    # Repairs: square patches of newer, darker, smoother asphalt with a sealed edge.
    rep = np.zeros((S, S))
    edge = np.zeros((S, S))
    for _ in range(3):
        x0, y0 = rng.integers(0, S - 300), rng.integers(0, S - 300)
        w, h_ = rng.integers(120, 300), rng.integers(90, 260)
        rep[y0:y0 + h_, x0:x0 + w] = 1.0
        edge[y0:y0 + 3, x0:x0 + w] = edge[y0 + h_ - 3:y0 + h_, x0:x0 + w] = 1.0
        edge[y0:y0 + h_, x0:x0 + 3] = edge[y0:y0 + h_, x0 + w - 3:x0 + w] = 1.0
    h = agg * 0.7 + fine * 0.3 - cracks * 0.8 - edge * 0.3
    albedo = norm01(agg * 0.5 + patches * 0.5 - oil * 0.5) * (1 - 0.35 * rep) * (1 - 0.5 * cracks)
    rough = norm01(fine * 0.4 + agg * 0.3 - oil * 0.6 + 0.3) * (1 - 0.15 * rep)
    save_set("Asphalt", None, albedo, rough, np.maximum(oil, np.maximum(cracks * 0.8, edge * 0.6)), h, 3.5)


def vinyl_tile():
    # 30 cm commercial VCT, 4 x 4 per 1.2 m texture, alternating warm grey / cream.
    n = 4
    cell = S // n
    ys, xs = np.mgrid[0:S, 0:S]
    checker = ((xs // cell + ys // cell) % 2).astype(np.float64)
    speck = noise(1.0) ** 2
    a = np.array([0.62, 0.60, 0.55])
    b = np.array([0.40, 0.39, 0.37])
    col = a[None, None, :] * (1 - checker[..., None]) + b[None, None, :] * checker[..., None]
    col *= (0.92 + 0.16 * speck)[..., None]
    grout = np.maximum(lines_mask(cell, 1.6, 0), lines_mask(cell, 1.6, 1))
    wear = norm01(fbm(260, 4)) ** 2
    col *= (1 - 0.25 * grout)[..., None]
    h = -grout + speck * 0.1
    save_set("VinylTile", col, norm01(speck * 0.5 + wear * 0.5), norm01(0.6 - wear * 0.5 + speck * 0.2), np.maximum(grout, wear * 0.6), h, 2.0)


def ceiling_tile():
    # 60 cm acoustic tile with fissures, 2 x 2 per 1.2 m texture; the T-bar grid is geometry.
    pits = noise(0.8) ** 6
    fiss = noise(0.5, 5.0) ** 8
    h = -pits * 2 - fiss
    edge = np.maximum(lines_mask(S // 2, 3, 0), lines_mask(S // 2, 3, 1))
    save_set("CeilingTile", None, norm01(pits + fiss), 0.8 + 0.2 * noise(4), np.maximum(pits, edge * 0.6), h - edge * 0.5, 2.5)


def wood():
    # Planked hardwood/laminate: grain along U, 4 planks across V.
    ys, xs = np.mgrid[0:S, 0:S] / S
    warp = fbm(120, 3) * 0.08
    rings = np.sin((ys + warp) * 2 * np.pi * 26 + noise(30, 300) * 6) * 0.5 + 0.5
    grain = noise(0.6, 40.0)
    plank = (np.floor(ys * 4) % 4) / 4.0
    tone = 0.85 + 0.3 * np.interp(plank, [0, 1], [0, 1]) * 0.5
    seams = lines_mask(S // 4, 1.5, 1)
    base = np.array([0.42, 0.26, 0.15])
    col = base[None, None, :] * (0.75 + 0.35 * rings * 0.6 + 0.2 * grain)[..., None] * tone[..., None]
    col *= (1 - 0.5 * seams)[..., None]
    save_set("Wood", col, norm01(rings * 0.5 + grain * 0.5), norm01(grain * 0.5 + rings * 0.3), seams, grain * 0.4 - seams, 1.5)


def fabric():
    # Awning canvas: woven threads, sun fade, rain streaks.
    ys, xs = np.mgrid[0:S, 0:S]
    weave = (np.sin(xs * 2 * np.pi / 6) * np.sin(ys * 2 * np.pi / 6)) * 0.5 + 0.5
    streaks = noise(1.0, 60.0)
    fade = norm01(fbm(240, 3))
    save_set("Fabric", None, norm01(fade * 0.6 + streaks * 0.4), 0.85 + 0.15 * weave, streaks ** 3, weave * 0.6, 2.0)


def slatwall():
    # Slatwall panel: horizontal grooves every 7.6 cm (3 in) on a 1.2 m texture.
    period = int(S * 0.076 / 1.2)
    groove = lines_mask(period, 3, 1)
    h = -groove * 2 + noise(2) * 0.05
    save_set("Slatwall", None, noise(80), 0.5 + 0.1 * noise(3), groove, h, 3.0)


def ground():
    # Planter soil with mulch chips.
    chips = noise(2.5, 6.0) ** 2
    soil = fbm(60, 4)
    col = np.dstack([0.22 + 0.15 * chips, 0.16 + 0.10 * chips, 0.10 + 0.05 * chips]) * (0.7 + 0.5 * soil)[..., None]
    save_set("Mulch", col, soil, 0.9 - chips * 0.2, 1 - chips, chips + soil * 0.5, 3.0)


def grass():
    blades = noise(0.5, 4.0)
    patches = norm01(fbm(200, 4))
    col = np.dstack([0.10 + 0.08 * patches, 0.20 + 0.12 * blades, 0.06 + 0.03 * blades])
    col = col * (1 - 0.35 * (patches ** 3))[..., None] + np.dstack([0.25, 0.22, 0.12])[0, 0][None, None, :] * (0.35 * patches ** 3)[..., None]
    save_set("Grass", col, blades, 0.85 + 0.1 * blades, 1 - blades, blades, 2.0)


# ---------------------------------------------------------------- graphics
def canvas(w, h, color=(0, 0, 0, 0)):
    return Image.new("RGBA", (w, h), color)


def text_center(draw, box, text, fnt, fill):
    l, t, r, b = draw.textbbox((0, 0), text, font=fnt)
    x = box[0] + (box[2] - box[0] - (r - l)) / 2 - l
    y = box[1] + (box[3] - box[1] - (b - t)) / 2 - t
    draw.text((x, y), text, font=fnt, fill=fill)


def weathered(img, amount=0.18, seed=0):
    """Sun-bleach and grime a painted sign."""
    r = np.random.default_rng(seed)
    a = np.asarray(img).astype(np.float64) / 255
    h, w = a.shape[:2]
    n = Image.fromarray((r.random((h // 8, w // 8)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC).filter(ImageFilter.GaussianBlur(6))
    n = np.asarray(n) / 255
    a[..., :3] = a[..., :3] * (1 - amount * n[..., None]) + amount * 0.5 * n[..., None] * 0.2
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8), img.mode)


def sign_quintero():
    # Painted sign band on the parapet: deep teal field, cream letters.
    w, h = 2048, 512
    img = canvas(w, h, (18, 70, 74, 255))
    d = ImageDraw.Draw(img)
    d.rectangle((14, 14, w - 15, h - 15), outline=(232, 226, 205, 255), width=10)
    d.rectangle((34, 34, w - 35, h - 35), outline=(232, 226, 205, 255), width=3)
    text_center(d, (0, 40, w, 330), "QUINTERO", font("Arial Black.ttf", 230), (236, 230, 210, 255))
    text_center(d, (0, 320, w, 470), "PAWN  ·  LOAN  ·  BUY  ·  SELL", font("Arial Bold.ttf", 92), (236, 230, 210, 255))
    weathered(img, 0.25, 3).convert("RGB").save(os.path.join(OUT, "T_Sign_Quintero.png"))


def window_vinyl():
    # White cut-vinyl lettering for the display windows (alpha = vinyl).
    w, h = 1024, 512
    img = canvas(w, h)
    d = ImageDraw.Draw(img)
    text_center(d, (0, 20, w, 230), "PAWN", font("Arial Black.ttf", 190), (245, 245, 240, 255))
    text_center(d, (0, 240, w, 330), "LOANS ON ANYTHING OF VALUE", font("Arial Bold.ttf", 46), (245, 245, 240, 255))
    text_center(d, (0, 340, w, 410), "TOOLS · GUITARS · ELECTRONICS · JEWELRY", font("Arial Bold.ttf", 34), (245, 245, 240, 255))
    text_center(d, (0, 420, w, 490), "SE HABLA ESPAÑOL", font("Arial Bold Italic.ttf", 40), (245, 245, 240, 255))
    img.save(os.path.join(OUT, "T_WindowVinyl.png"))


def neon_open():
    w, h = 1024, 512
    img = canvas(w, h, (0, 0, 0, 255))
    glow = canvas(w, h, (0, 0, 0, 255))
    for target, width in ((glow, 26), (img, 9)):
        d = ImageDraw.Draw(target)
        d.rounded_rectangle((40, 60, w - 40, h - 60), radius=60, outline=(60, 170, 255, 255), width=width)
        text_center(d, (0, 80, w, h - 80), "OPEN", font("Arial Rounded Bold.ttf", 260), (255, 70, 60, 255) if target is img else (255, 40, 30, 255))
    glow = glow.filter(ImageFilter.GaussianBlur(18))
    out = Image.blend(glow, img, 0.6)
    out.convert("RGB").save(os.path.join(OUT, "T_NeonOpen.png"))


def posters():
    items = [
        ("T_Poster_WeBuy", (226, 222, 210), [("WE BUY", "Arial Black.ttf", 150, (24, 24, 26)), ("WATCHES · TOOLS · GUITARS", "Arial Bold.ttf", 48, (150, 30, 28)),
                                            ("INSTANT CASH", "Arial Black.ttf", 92, (24, 24, 26)), ("ASK AT THE COUNTER", "Arial.ttf", 40, (60, 60, 60))]),
        ("T_Poster_Layaway", (28, 64, 92), [("LAYAWAY", "Arial Black.ttf", 140, (240, 236, 220)), ("AVAILABLE", "Arial Black.ttf", 110, (240, 236, 220)),
                                           ("20% DOWN HOLDS ANY ITEM 90 DAYS", "Arial Bold.ttf", 40, (200, 220, 235))]),
        ("T_Poster_NoRefunds", (240, 238, 232), [("ALL SALES", "Arial Black.ttf", 120, (150, 26, 24)), ("FINAL", "Arial Black.ttf", 170, (150, 26, 24)),
                                                ("NO REFUNDS · NO EXCHANGES", "Arial Bold.ttf", 44, (30, 30, 30)), ("TODAS LAS VENTAS SON FINALES", "Arial Bold.ttf", 38, (30, 30, 30))]),
        ("T_Poster_Fight", (14, 14, 16), [("CALUSA COUNTY", "Arial Bold.ttf", 54, (200, 200, 200)), ("FIGHT NIGHT", "Arial Black.ttf", 140, (220, 60, 50)),
                                         ("SAT · PORT ALAMAR ARMORY", "Arial Bold.ttf", 48, (230, 230, 230)), ("DOORS 7PM", "Arial Black.ttf", 80, (230, 230, 230))]),
    ]
    for name, bg, lines in items:
        w, h = 768, 1024
        img = canvas(w, h, bg + (255,))
        d = ImageDraw.Draw(img)
        y = 90
        for text, f, size, col in lines:
            fnt = font(f, size)
            l, t, r, b = d.textbbox((0, 0), text, font=fnt)
            while r - l > w - 80 and size > 20:
                size -= 4
                fnt = font(f, size)
                l, t, r, b = d.textbbox((0, 0), text, font=fnt)
            text_center(d, (0, y, w, y + (b - t) + 20), text, fnt, col + (255,))
            y += (b - t) + 70
        weathered(img, 0.2, hash(name) % 1000).convert("RGB").save(os.path.join(OUT, name + ".png"))


def screens():
    # A TV showing a muted weather channel (tropical storm cone) and a CCTV quad view.
    w, h = 1024, 576
    img = canvas(w, h, (16, 40, 86, 255))
    d = ImageDraw.Draw(img)
    for i in range(h):
        d.line((0, i, w, i), fill=(16 + i // 18, 40 + i // 14, 86 + i // 10, 255))
    d.polygon([(250, 470), (520, 140), (760, 120), (600, 300), (330, 500)], fill=(250, 250, 255, 70))
    d.ellipse((470, 115, 560, 205), outline=(255, 90, 70, 255), width=8)
    d.line((515, 160, 420, 300, 340, 420), fill=(255, 255, 255, 255), width=5)
    d.rectangle((0, h - 92, w, h), fill=(180, 24, 22, 255))
    text_center(d, (20, h - 92, w - 20, h), "TROPICAL STORM INES  ·  GULF COAST WATCH", font("Arial Black.ttf", 30), (255, 255, 255, 255))
    d.text((40, 30), "CHANNEL 7 FIRST ALERT", font=font("Arial Bold.ttf", 34), fill=(255, 255, 255, 255))
    img.convert("RGB").save(os.path.join(OUT, "T_Screen_Weather.png"))

    img = canvas(w, h, (8, 10, 10, 255))
    d = ImageDraw.Draw(img)
    for qx in range(2):
        for qy in range(2):
            x0, y0 = qx * w // 2 + 6, qy * h // 2 + 6
            x1, y1 = x0 + w // 2 - 12, y0 + h // 2 - 12
            shade = np.random.default_rng(qx * 2 + qy).integers(50, 90)
            d.rectangle((x0, y0, x1, y1), fill=(shade, shade + 6, shade, 255))
            # simple shapes suggesting counters and shelves
            d.rectangle((x0 + 40, y1 - 90, x1 - 60, y1 - 50), fill=(shade + 40, shade + 46, shade + 40, 255))
            d.rectangle((x0 + 20, y0 + 30, x0 + 60, y1 - 100), fill=(shade - 20, shade - 14, shade - 20, 255))
            d.text((x0 + 10, y0 + 6), "CAM %d   %s" % (qx * 2 + qy + 1, ["FLOOR", "COUNTER", "BACK DOOR", "OFFICE"][qx * 2 + qy]), font=font("Andale Mono.ttf", 20), fill=(220, 230, 220, 255))
    arr = np.asarray(img).astype(np.float64)
    arr[::3, :, :3] *= 0.82  # scanlines
    Image.fromarray(arr.astype(np.uint8)).convert("RGB").save(os.path.join(OUT, "T_Screen_CCTV.png"))


def mural():
    # Las Palmas street mural for the shop's side wall: sunset, gulf, palms, a heron. 2048 x 1024.
    w, h = 2048, 1024
    img = canvas(w, h, (0, 0, 0, 255))
    d = ImageDraw.Draw(img)
    top, mid = np.array([255, 120, 90]), np.array([255, 196, 140])
    for y in range(int(h * 0.62)):
        t = y / (h * 0.62)
        c = top * (1 - t) + mid * t
        d.line((0, y, w, y), fill=tuple(int(v) for v in c) + (255,))
    d.ellipse((w * 0.58, h * 0.28, w * 0.58 + 360, h * 0.28 + 360), fill=(255, 236, 190, 255))
    for y in range(int(h * 0.62), h):
        t = (y - h * 0.62) / (h * 0.38)
        c = np.array([40, 120, 150]) * (1 - t) + np.array([18, 60, 92]) * t
        d.line((0, y, w, y), fill=tuple(int(v) for v in c) + (255,))
    for i in range(18):
        yy = h * 0.66 + i * 18
        d.line((w * 0.5 - 300 + i * 10, yy, w * 0.5 + 400 - i * 6, yy), fill=(255, 220, 170, 140), width=4)
    def palm(x, base, height, lean):
        # Curved trunk, then drooping fronds drawn as tapered arcs.
        pts = [(x + lean * (k / 20) ** 1.6, base - height * k / 20) for k in range(21)]
        for k in range(20):
            d.line((pts[k], pts[k + 1]), fill=(36, 26, 30, 255), width=int(40 - k * 0.8))
        tx, ty = pts[-1]
        for a in np.linspace(0, 2 * math.pi, 11, endpoint=False):
            length = 260
            arc = []
            for k in range(13):
                f = k / 12
                arc.append((tx + math.cos(a) * length * f, ty - 30 * math.sin(f * math.pi) + 150 * f * f + math.sin(a) * 50 * f))
            for k in range(12):
                d.line((arc[k], arc[k + 1]), fill=(30, 22, 28, 255), width=max(4, int(26 * (1 - k / 12))))
    palm(280, h, 760, 90)
    palm(470, h, 600, -40)
    palm(1780, h, 820, -110)
    d.polygon([(1150, 600), (1200, 470), (1235, 430), (1270, 440), (1240, 470), (1215, 600)], fill=(240, 240, 236, 255))
    d.line((1180, 600, 1170, 700), fill=(240, 240, 236, 255), width=8)
    d.line((1200, 600, 1205, 700), fill=(240, 240, 236, 255), width=8)
    text_center(d, (0, 40, w, 210), "BIENVENIDOS A LAS PALMAS", font("Arial Black.ttf", 110), (255, 250, 236, 255))
    weathered(img, 0.3, 77).convert("RGB").save(os.path.join(OUT, "T_Mural_LasPalmas.png"))


def street_signs():
    for name, text in (("T_StreetSign_Flores", "AVENIDA FLORES"), ("T_StreetSign_8th", "8TH ST")):
        w, h = 1024, 256
        img = canvas(w, h, (14, 96, 58, 255))
        d = ImageDraw.Draw(img)
        d.rounded_rectangle((10, 10, w - 11, h - 11), radius=22, outline=(240, 240, 236, 255), width=8)
        text_center(d, (0, 0, w, h), text, font("DIN Alternate Bold.ttf", 150), (245, 245, 240, 255))
        img.convert("RGB").save(os.path.join(OUT, name + ".png"))
    w, h = 512, 768
    img = canvas(w, h, (20, 70, 140, 255))
    d = ImageDraw.Draw(img)
    text_center(d, (0, 40, w, 260), "BUS", font("Arial Black.ttf", 180), (250, 250, 250, 255))
    text_center(d, (0, 280, w, 380), "CALUSA TRANSIT", font("Arial Bold.ttf", 56), (250, 250, 250, 255))
    text_center(d, (0, 420, w, 640), "12", font("Arial Black.ttf", 200), (255, 255, 255, 255))
    img.convert("RGB").save(os.path.join(OUT, "T_BusStopSign.png"))


def sign_meridian():
    # Varga's development billboard on the lots cleared after the hurricane.
    w, h = 2048, 820
    img = canvas(w, h, (244, 244, 240, 255))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / h
        d.line((0, y, int(w * 0.42), y), fill=(int(18 + 30 * t), int(44 + 40 * t), int(70 + 50 * t), 255))
    for k, (bx, bw, bh) in enumerate(((120, 160, 560), (310, 130, 470), (470, 180, 640), (680, 110, 380))):
        d.rectangle((bx, h - 60 - bh, bx + bw, h - 60), fill=(220, 232, 240, 255))
        for fy in range(h - 60 - bh + 20, h - 70, 34):
            d.line((bx + 12, fy, bx + bw - 12, fy), fill=(120, 150, 175, 255), width=6)
    d.text((int(w * 0.46), 110), "FUTURE HOME OF", font=font("Arial Bold.ttf", 64), fill=(90, 96, 104, 255))
    d.text((int(w * 0.46), 190), "MERIDIAN", font=font("Arial Black.ttf", 160), fill=(18, 44, 70, 255))
    d.text((int(w * 0.46), 400), "SHORES", font=font("Arial Black.ttf", 160), fill=(18, 44, 70, 255))
    d.text((int(w * 0.46), 640), "LUXURY BAYSIDE RESIDENCES  ·  A VARGA DEVELOPMENT", font=font("Arial Bold.ttf", 34), fill=(90, 96, 104, 255))
    d.text((int(w * 0.46), 710), "Rebuilding Port Alamar, together.", font=font("Arial Italic.ttf", 44), fill=(120, 126, 134, 255))
    weathered(img, 0.15, 21).convert("RGB").save(os.path.join(OUT, "T_Sign_Meridian.png"))


def las_palmas_signs():
    """One painted sign per Avenida Flores business (see LasPalmasData.SIGNS)."""
    import sys
    sys.path.insert(0, HERE)
    from LasPalmasData import SIGNS
    for i, (name, (lines, bg, fg, style)) in enumerate(SIGNS.items()):
        if style == "stop":
            w = h = 512
            img = canvas(w, h)
            d = ImageDraw.Draw(img)
            pts = [(w / 2 + 240 * math.cos(math.radians(22.5 + 45 * k)), h / 2 + 240 * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
            d.polygon(pts, fill=(255, 255, 255, 255))
            pts = [(w / 2 + 222 * math.cos(math.radians(22.5 + 45 * k)), h / 2 + 222 * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
            d.polygon(pts, fill=bg + (255,))
            text_center(d, (0, 150, w, 330), lines[0], font("Arial Bold.ttf", 150), fg + (255,))
            text_center(d, (0, 320, w, 400), lines[1], font("Arial Bold.ttf", 60), fg + (255,))
            img.save(os.path.join(OUT, "T_%s.png" % name))
            continue
        w, h = (1024, 256) if style != "board" else (768, 512)
        img = canvas(w, h, bg + (255,))
        d = ImageDraw.Draw(img)
        if style == "plaque":
            d.rectangle((6, 6, w - 7, h - 7), outline=fg + (255,), width=4)
            size = 92
            fnt = font("Baskerville.ttc", size)
            while d.textbbox((0, 0), lines[0], font=fnt)[2] > w - 80:
                size -= 4
                fnt = font("Baskerville.ttc", size)
            text_center(d, (0, 0, w, h), lines[0], fnt, fg + (255,))
        else:
            d.rectangle((8, 8, w - 9, h - 9), outline=fg + (255,), width=6)
            heads = ("Arial Black.ttf", "DIN Condensed Bold.ttf", "Arial Rounded Bold.ttf", "Copperplate.ttc")
            head = heads[i % len(heads)]
            main_h = h * (0.62 if len(lines) > 1 else 0.9)
            size = int(main_h * 0.75)
            fnt = font(head, size)
            while d.textbbox((0, 0), lines[0], font=fnt)[2] > w - 70 and size > 20:
                size -= 4
                fnt = font(head, size)
            text_center(d, (0, 10, w, 10 + main_h), lines[0], fnt, fg + (255,))
            if len(lines) > 1:
                sub = font("Arial Bold.ttf", int(h * 0.15))
                while d.textbbox((0, 0), lines[1], font=sub)[2] > w - 70:
                    sub = font("Arial Bold.ttf", sub.size - 2)
                text_center(d, (0, main_h, w, h - 14), lines[1], sub, fg + (255,))
        weathered(img, 0.22, 100 + i).convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
    print("signs", len(SIGNS))


def detail_graphics():
    """Las Palmas detail pass: side-wall murals, graffiti tags, chain-link and a lot sign."""
    w, h = 2048, 1024
    # 1. "Las Palmas no se vende": protest mural aimed at Varga's buyouts.
    img = canvas(w, h, (238, 226, 196, 255))
    d = ImageDraw.Draw(img)
    for k in range(9):  # sun rays
        a0 = math.radians(180 + k * 20)
        d.polygon([(w * 0.5, h * 1.05), (w * 0.5 + 1400 * math.cos(a0), h * 1.05 + 1400 * math.sin(a0)),
                   (w * 0.5 + 1400 * math.cos(a0 + 0.17), h * 1.05 + 1400 * math.sin(a0 + 0.17))], fill=(236, 150, 96, 255) if k % 2 else (226, 110, 80, 255))
    d.ellipse((w * 0.5 - 260, h - 260, w * 0.5 + 260, h + 260), fill=(250, 214, 120, 255))
    for k, x0 in enumerate(range(80, w, 260)):  # row of little houses
        hh = 180 + (k * 37) % 90
        col = [(40, 120, 130), (220, 120, 110), (120, 170, 140), (90, 130, 190)][k % 4]
        d.rectangle((x0, h - 90 - hh, x0 + 200, h - 90), fill=col + (255,))
        d.polygon([(x0 - 15, h - 90 - hh), (x0 + 100, h - 150 - hh), (x0 + 215, h - 90 - hh)], fill=(150, 60, 40, 255))
        d.rectangle((x0 + 80, h - 200, x0 + 120, h - 90), fill=(30, 30, 34, 255))
    d.rectangle((0, h - 90, w, h), fill=(30, 70, 90, 255))
    text_center(d, (0, 40, w, 330), "LAS PALMAS", font("Arial Black.ttf", 240), (24, 40, 60, 255))
    text_center(d, (0, 320, w, 500), "NO SE VENDE", font("Arial Black.ttf", 170), (190, 40, 36, 255))
    weathered(img, 0.3, 501).convert("RGB").save(os.path.join(OUT, "T_Mural_NoSeVende.png"))
    # 2. Sea turtle and reef, "Calusa County".
    img = canvas(w, h, (0, 0, 0, 255))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / h
        d.line((0, y, w, y), fill=(int(20 + 30 * (1 - t)), int(110 + 70 * (1 - t)), int(150 + 60 * (1 - t)), 255))
    for k in range(14):
        x, y, r = (k * 173) % w, h - 60 - (k * 59) % 160, 40 + (k * 31) % 60
        d.ellipse((x - r, y - r, x + r, y + r), fill=[(240, 120, 110), (250, 180, 90), (120, 200, 160)][k % 3] + (255,))
    cx, cy = w * 0.55, h * 0.48
    d.ellipse((cx - 330, cy - 200, cx + 330, cy + 200), fill=(70, 110, 60, 255))
    for i in range(5):
        for j in range(3):
            d.ellipse((cx - 250 + i * 110, cy - 150 + j * 100, cx - 170 + i * 110, cy - 80 + j * 100), fill=(110, 150, 80, 255))
    d.ellipse((cx + 300, cy - 70, cx + 470, cy + 60), fill=(150, 170, 110, 255))
    d.ellipse((cx + 420, cy - 30, cx + 445, cy - 5), fill=(20, 20, 20, 255))
    for fx, fy, ang in ((-240, -170, -0.6), (-240, 170, 0.6), (220, -180, -0.4), (220, 180, 0.4)):
        d.polygon([(cx + fx, cy + fy), (cx + fx - 220 * math.cos(ang), cy + fy + 160 * math.sin(ang) * (1 if fy > 0 else -1)),
                   (cx + fx + 40, cy + fy + (60 if fy > 0 else -60))], fill=(130, 160, 100, 255))
    text_center(d, (0, 40, w * 0.6, 220), "CALUSA COUNTY", font("Arial Black.ttf", 120), (250, 246, 232, 255))
    text_center(d, (0, 200, w * 0.6, 320), "PROTECT OUR GULF", font("Arial Bold.ttf", 70), (250, 246, 232, 255))
    weathered(img, 0.25, 502).convert("RGB").save(os.path.join(OUT, "T_Mural_Turtle.png"))
    # 3. Delphine: "We rebuild" with hands raising a roof beam, the storm date.
    img = canvas(w, h, (32, 44, 72, 255))
    d = ImageDraw.Draw(img)
    for k in range(40):
        x0 = (k * 97) % w
        d.line((x0, 0, x0 - 260, h), fill=(60, 80, 120, 255), width=8)  # rain streaks
    d.rectangle((w * 0.18, h * 0.34, w * 0.82, h * 0.42), fill=(200, 150, 90, 255))
    for k in range(6):
        x = w * (0.22 + k * 0.11)
        d.rounded_rectangle((x - 45, h * 0.42, x + 45, h * 0.92), radius=40, fill=[(130, 80, 50), (190, 140, 100), (90, 60, 40)][k % 3] + (255,))
        d.ellipse((x - 70, h * 0.36, x + 70, h * 0.5), fill=[(130, 80, 50), (190, 140, 100), (90, 60, 40)][k % 3] + (255,))
    text_center(d, (0, 30, w, 230), "DELPHINE COULDN'T DROWN US", font("Arial Black.ttf", 110), (250, 240, 220, 255))
    text_center(d, (0, h - 110, w, h - 20), "WE REBUILD  ·  JUNTOS", font("Arial Black.ttf", 80), (250, 220, 120, 255))
    weathered(img, 0.3, 503).convert("RGB").save(os.path.join(OUT, "T_Mural_Rebuild.png"))
    # Graffiti tags (alpha), spray-painted look.
    for n, (text, col) in enumerate((("LP KINGS", (40, 170, 220)), ("DELPHINE 2Y", (230, 70, 140)))):
        img = canvas(1024, 512)
        d = ImageDraw.Draw(img)
        fnt = font("Brush Script.ttf", 150) if n else font("Chalkduster.ttf", 170)
        for dx, dy, c in ((10, 10, (15, 15, 18, 255)), (0, 0, col + (255,))):
            text_center(d, (dx, dy, 1024 + dx, 512 + dy), text, fnt, c)
        img = img.filter(ImageFilter.GaussianBlur(1.2))
        img.save(os.path.join(OUT, "T_Graffiti_%d.png" % (n + 1)))
    # Chain-link fence (tileable diamond mesh, 1 m per tile), alpha = wire.
    S2 = 512
    img = canvas(S2, S2)
    d = ImageDraw.Draw(img)
    step = S2 // 8
    for k in range(-8, 17):
        for ox in (-S2, 0, S2):
            d.line((k * step + ox, 0, k * step + S2 + ox, S2), fill=(170, 172, 168, 255), width=6)
            d.line((k * step + ox, S2, k * step + S2 + ox, 0), fill=(170, 172, 168, 255), width=6)
    img.save(os.path.join(OUT, "T_ChainLink.png"))
    # Lot sign on the fence.
    img = canvas(1024, 512, (244, 244, 240, 255))
    d = ImageDraw.Draw(img)
    d.rectangle((10, 10, 1013, 501), outline=(160, 26, 24, 255), width=12)
    text_center(d, (0, 30, 1024, 220), "NO TRESPASSING", font("Arial Black.ttf", 92), (160, 26, 24, 255))
    text_center(d, (0, 220, 1024, 330), "PRIVATE PROPERTY · PROPIEDAD PRIVADA", font("Arial Bold.ttf", 40), (30, 30, 34, 255))
    text_center(d, (0, 340, 1024, 460), "VARGA DEVELOPMENT GROUP · MERIDIAN SHORES PHASE II", font("Arial Bold.ttf", 28), (30, 50, 80, 255))
    weathered(img, 0.15, 504).convert("RGB").save(os.path.join(OUT, "T_Sign_NoTrespass.png"))
    print("detail graphics")


def vignette():
    """Soft radial vignette for the title screen (UI texture, power of two)."""
    n = 1024
    yy, xx = np.mgrid[0:n, 0:n] / (n - 1) * 2 - 1
    r = np.sqrt((xx * 0.9) ** 2 + (yy * 1.15) ** 2)
    a = np.clip((r - 0.55) / 0.75, 0, 1) ** 1.6 * 0.85
    img = np.zeros((n, n, 4), dtype=np.uint8)
    img[..., 3] = (a * 255).astype(np.uint8)
    Image.fromarray(img, "RGBA").save(os.path.join(OUT, "T_Vignette.png"))


def exit_sign():
    w, h = 512, 256
    img = canvas(w, h, (16, 16, 16, 255))
    d = ImageDraw.Draw(img)
    text_center(d, (0, 0, w, h), "EXIT", font("Arial Bold.ttf", 170), (255, 40, 30, 255))
    img.convert("RGB").save(os.path.join(OUT, "T_ExitSign.png"))


def corkboard():
    # Office cork board: photos (one of Tomas on his salvage boat), receipts, a tide chart.
    w, h = 1024, 768
    base = (np.dstack([noise(1.2)[:h, :w] * 0.25 + 0.55, noise(1.2)[:h, :w] * 0.18 + 0.38, noise(1.2)[:h, :w] * 0.1 + 0.22]) * 255).astype(np.uint8)
    img = Image.fromarray(base, "RGB").convert("RGBA")
    d = ImageDraw.Draw(img)
    r = np.random.default_rng(5)
    for i in range(9):
        x, y = r.integers(30, w - 260), r.integers(30, h - 220)
        cw, ch = r.integers(150, 240), r.integers(110, 190)
        kind = i % 3
        if kind == 0:  # photo: sea, boat, figure
            d.rectangle((x, y, x + cw, y + ch), fill=(236, 232, 222, 255))
            d.rectangle((x + 8, y + 8, x + cw - 8, y + ch * 0.55), fill=(120, 170, 200, 255))
            d.rectangle((x + 8, y + ch * 0.55, x + cw - 8, y + ch - 24), fill=(40, 90, 120, 255))
            d.polygon([(x + 30, y + ch * 0.55), (x + cw - 40, y + ch * 0.55), (x + cw - 60, y + ch * 0.65), (x + 46, y + ch * 0.65)], fill=(230, 230, 225, 255))
            d.rectangle((x + cw * 0.45, y + ch * 0.32, x + cw * 0.5, y + ch * 0.55), fill=(60, 40, 30, 255))
        elif kind == 1:  # receipt
            d.rectangle((x, y, x + cw * 0.6, y + ch * 1.2), fill=(248, 246, 240, 255))
            for k in range(9):
                d.line((x + 10, y + 16 + k * 16, x + cw * 0.6 - 12 - (k % 3) * 14, y + 16 + k * 16), fill=(90, 90, 96, 255), width=3)
        else:  # tide chart
            d.rectangle((x, y, x + cw, y + ch), fill=(250, 250, 246, 255))
            pts = [(x + 10 + k * (cw - 20) / 30, y + ch / 2 + math.sin(k / 3.0) * ch * 0.3) for k in range(31)]
            d.line(pts, fill=(30, 80, 160, 255), width=4)
        d.ellipse((x + cw / 2 - 7, y - 4, x + cw / 2 + 7, y + 10), fill=(200, 30, 30, 255))
    img.convert("RGB").save(os.path.join(OUT, "T_CorkBoard.png"))


def palm_frond():
    # One pinnate frond on a transparent background, base at the bottom, tip at the top.
    # Leaflets are narrow with clear gaps between them so the alpha mask still reads as
    # separate leaflets in the lower mips (a solid outline looked like a green paddle).
    w, h = 512, 1024
    img = canvas(w, h)
    d = ImageDraw.Draw(img)
    r = np.random.default_rng(42)
    cx = w / 2
    n = 30
    for k in range(n):
        t = (k + 0.5) / n
        y = h - 40 - t * (h - 160)
        length = w * 0.47 * (math.sin(min(1.0, t * 1.15) * math.pi) ** 0.6) + 18
        for side in (-1, 1):
            droop = 70 + 50 * t + r.uniform(-8, 8)
            ln = length * r.uniform(0.88, 1.0)
            base_w, tip = 7.0, (cx + side * ln, y - droop)
            mid = (cx + side * ln * 0.5, y - droop * 0.28)
            # olive green, greyer toward the tip, the odd sun-burnt brown tip
            g = r.uniform(0.85, 1.1)
            col = (int((62 + 20 * t) * g), int((92 + 14 * (1 - t)) * g), int(44 * g), 255)
            d.polygon([(cx, y - base_w), mid, tip, (mid[0], mid[1] + base_w * 1.3), (cx, y + base_w)], fill=col)
            if r.random() < 0.25:
                d.polygon([(tip[0] - side * 22, tip[1] + 9), tip, (tip[0] - side * 22, tip[1] + 2)], fill=(122, 98, 58, 255))
    d.line((cx, h - 4, cx, 40), fill=(118, 116, 72, 255), width=9)   # rachis
    d.line((cx, h - 4, cx, h - 70), fill=(110, 92, 60, 255), width=14)  # petiole
    img.save(os.path.join(OUT, "T_PalmFrond.png"))


def guitar_finish():
    # Sunburst finish for guitar bodies (radial: amber centre, dark edge).
    w = h = 512
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.sqrt(((xx - w / 2) / (w / 2)) ** 2 + ((yy - h / 2) / (h / 2)) ** 2)
    t = np.clip((r - 0.3) / 0.7, 0, 1) ** 1.4
    centre = np.array([0.80, 0.48, 0.16])
    edge = np.array([0.08, 0.03, 0.02])
    col = centre[None, None, :] * (1 - t[..., None]) + edge[None, None, :] * t[..., None]
    save_rgb(col, "T_Sunburst")


# ---------------------------------------------------------------- Port Alamar beyond Las Palmas
def pavers():
    """Plaza and promenade pavers: 20 x 10 cm clay bricks in a herringbone-free running bond."""
    rows, cols = 10, 5                       # 1 m texture: 10 courses of 0.1 m, 5 bricks of 0.2 m
    ch, cw = S // rows, S // cols
    ys, xs = np.mgrid[0:S, 0:S]
    off = (ys // ch) % 2 * (cw // 2)
    bx = (xs + off) // cw
    by = ys // ch
    rid = (bx * 73 + by * 151) % 97 / 97.0
    tone = np.array([0.55, 0.36, 0.26])
    col = tone[None, None, :] * (0.78 + 0.35 * rid[..., None])
    jx = np.minimum((xs + off) % cw, cw - (xs + off) % cw)
    jy = np.minimum(ys % ch, ch - ys % ch)
    joint = np.clip(1.0 - np.minimum(jx, jy) / 3.0, 0, 1)
    col = col * (1 - 0.55 * joint[..., None]) + 0.25 * joint[..., None]
    wear = norm01(fbm(220, 4))
    h = (1 - joint) * 0.8 + noise(1.0) * 0.2
    save_set("Pavers", col, norm01(rid * 0.5 + wear * 0.5), norm01(0.6 + wear * 0.3 + joint * 0.4), np.maximum(joint, wear ** 3), h, 3.0)


def water():
    """Soft rolling ripples for the bay (normal + masks); the material pans two copies."""
    h = fbm(70, 4, aniso=1.6) * 0.7 + fbm(18, 3) * 0.3
    save_set("Water", None, norm01(h), np.full((S, S), 0.1), np.zeros((S, S)), h, 6.0)


def city_signs():
    """Signs for downtown and the Las Palmas back streets (see CityPlan.CITY_SIGNS)."""
    import sys
    sys.path.insert(0, HERE)
    from CityPlan import CITY_SIGNS
    for i, (name, (lines, bg, fg, style)) in enumerate(CITY_SIGNS.items()):
        w, h = 1024, 256
        if style == "highway":
            # Overhead guide sign: EXIT tab, destination in two lines, an up-right arrow.
            w, h = 1024, 384
            img = canvas(w, h, bg + (255,))
            d = ImageDraw.Draw(img)
            d.rounded_rectangle((8, 8, w - 9, h - 9), 22, outline=fg + (255,), width=8)
            d.rectangle((w - 300, 8, w - 9, 92), fill=fg + (255,))
            text_center(d, (w - 300, 8, w - 9, 92), lines[0], font("Arial Bold.ttf", 58), bg + (255,))
            text_center(d, (40, 100, w - 120, 230), lines[1], font("Arial Bold.ttf", 92), fg + (255,))
            text_center(d, (40, 230, w - 120, 350), lines[2], font("Arial Bold.ttf", 76), fg + (255,))
            d.polygon([(w - 95, 160), (w - 40, 110), (w - 40, 200)], fill=fg + (255,))
            d.line([(w - 60, 300), (w - 60, 150)], fill=fg + (255,), width=18)
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        if style == "shield":
            w, h = 512, 512
            img = canvas(w, h, (20, 90, 60, 255))
            d = ImageDraw.Draw(img)
            shape = [(56, 70), (256, 40), (456, 70), (440, 300), (256, 480), (72, 300)]
            d.polygon(shape, fill=(250, 250, 250, 255))
            d.polygon([(76, 86), (256, 58), (436, 86), (432, 150), (80, 150)], fill=(170, 24, 36, 255))
            d.polygon([(80, 160), (432, 160), (420, 296), (256, 456), (92, 296)], fill=(22, 52, 140, 255))
            text_center(d, (80, 60, 432, 150), lines[0], font("Arial Bold.ttf", 54), (250, 250, 250, 255))
            text_center(d, (90, 170, 420, 420), lines[1], font("Arial Bold.ttf", 210), (250, 250, 250, 255))
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        if style == "closed":
            w, h = 1024, 512
            img = canvas(w, h, bg + (255,))
            d = ImageDraw.Draw(img)
            d.rectangle((10, 10, w - 11, h - 11), outline=fg + (255,), width=10)
            for k, line in enumerate(lines):
                text_center(d, (30, 40 + k * 150, w - 30, 180 + k * 150), line, font("Arial Bold.ttf", 120 if k == 0 else 64), fg + (255,))
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        if style in ("crown", "deco", "script"):
            img = canvas(w, h, bg + (255,))
            d = ImageDraw.Draw(img)
            face = {"crown": "Futura.ttc", "deco": "Futura.ttc", "script": "SnellRoundhand.ttc"}[style]
            size = 190 if style != "script" else 210
            fnt = font(face, size)
            while d.textbbox((0, 0), lines[0], font=fnt)[2] > w - 60 and size > 30:
                size -= 6
                fnt = font(face, size)
            if style == "deco":  # neon tube glow: a soft halo under the letters
                glow = canvas(w, h, (0, 0, 0, 0))
                gd = ImageDraw.Draw(glow)
                text_center(gd, (0, 0, w, h), lines[0], fnt, fg + (255,))
                glow = glow.filter(ImageFilter.GaussianBlur(12))
                img.alpha_composite(glow)
            text_center(d, (0, 0, w, h), lines[0], fnt, fg + (255,))
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        if style == "street":
            img = canvas(w, h, bg + (255,))
            d = ImageDraw.Draw(img)
            d.rectangle((10, 10, w - 11, h - 11), outline=fg + (255,), width=8)
            text_center(d, (0, 0, w, h), lines[0], font("Arial Bold.ttf", 150), fg + (255,))
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        img = canvas(w, h, bg + (255,))
        d = ImageDraw.Draw(img)
        if style == "plaque":
            d.rectangle((6, 6, w - 7, h - 7), outline=fg + (255,), width=4)
            n = len(lines)
            for k, line in enumerate(lines):
                size = 92 if n == 1 else (70 if k == n - 1 else 46)
                fnt = font("Baskerville.ttc", size)
                while d.textbbox((0, 0), line, font=fnt)[2] > w - 80:
                    size -= 4
                    fnt = font("Baskerville.ttc", size)
                y0 = k * h / n
                text_center(d, (0, y0, w, y0 + h / n), line, fnt, fg + (255,))
            img.convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
            continue
        d.rectangle((8, 8, w - 9, h - 9), outline=fg + (255,), width=6)
        heads = ("Arial Black.ttf", "DIN Condensed Bold.ttf", "Arial Rounded Bold.ttf", "Copperplate.ttc")
        head = heads[i % len(heads)]
        main_h = h * (0.62 if len(lines) > 1 else 0.9)
        size = int(main_h * 0.75)
        fnt = font(head, size)
        while d.textbbox((0, 0), lines[0], font=fnt)[2] > w - 70 and size > 20:
            size -= 4
            fnt = font(head, size)
        text_center(d, (0, 10, w, 10 + main_h), lines[0], fnt, fg + (255,))
        if len(lines) > 1:
            sub = font("Arial Bold.ttf", int(h * 0.15))
            while d.textbbox((0, 0), lines[1], font=sub)[2] > w - 70:
                sub = font("Arial Bold.ttf", sub.size - 2)
            text_center(d, (0, main_h, w, h - 14), lines[1], sub, fg + (255,))
        weathered(img, 0.18, 300 + i).convert("RGB").save(os.path.join(OUT, "T_%s.png" % name))
    print("city signs", len(CITY_SIGNS))


def screens_and_plaque():
    """Masked screens (MiMo cheese-hole wall, breeze block) and the Delphine memorial plaque."""
    w = h = 512
    img = canvas(w, h, (236, 234, 226, 255))
    d = ImageDraw.Draw(img)
    for j in range(4):
        for i in range(4):
            cx, cy = (i + 0.5 + 0.5 * (j % 2)) * w / 4, (j + 0.5) * h / 4
            r = 38 + 14 * ((i + j) % 2)
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(0, 0, 0, 0))
    img.save(os.path.join(OUT, "T_Screen_CheeseHole.png"))
    img = canvas(w, h, (226, 222, 210, 255))
    d = ImageDraw.Draw(img)
    for j in range(4):
        for i in range(4):
            x0, y0 = i * w / 4, j * h / 4
            q = w / 4
            d.ellipse((x0 + q * 0.18, y0 + q * 0.18, x0 + q * 0.82, y0 + q * 0.82), fill=(0, 0, 0, 0))
            d.ellipse((x0 + q * 0.36, y0 + q * 0.36, x0 + q * 0.64, y0 + q * 0.64), fill=(226, 222, 210, 255))
    img.save(os.path.join(OUT, "T_Screen_BreezeBlock.png"))
    w, h = 1024, 716
    img = canvas(w, h, (64, 56, 46, 255))
    d = ImageDraw.Draw(img)
    d.rectangle((12, 12, w - 13, h - 13), outline=(206, 180, 120, 255), width=6)
    gold = (220, 196, 140, 255)
    text_center(d, (0, 30, w, 130), "HURACÁN DELPHINE", font("Baskerville.ttc", 76), gold)
    text_center(d, (0, 120, w, 180), "In memory of the neighbours we lost", font("Baskerville.ttc", 38), gold)
    names = ["A. Barrios", "M. Castillo", "R. Delgado", "J. Esposito", "L. Fuentes", "C. Guerra", "T. Hall", "D. Ibarra",
             "S. Jiménez", "P. Lindqvist", "E. Morales", "N. Ortega", "G. Peña", "H. Quiroga", "V. Rojas", "K. Sato"]
    f = font("Baskerville.ttc", 34)
    for k, nm in enumerate(names):
        cx = (k % 4 + 0.5) * w / 4
        cy = 230 + (k // 4) * 62
        text_center(d, (cx - 120, cy, cx + 120, cy + 50), nm, f, gold)
    text_center(d, (0, h - 140, w, h - 60), "Las Palmas se levanta", font("Baskerville.ttc", 44), gold)
    weathered(img, 0.15, 77).convert("RGB").save(os.path.join(OUT, "T_Plaque_Delphine.png"))


if __name__ == "__main__":
    stucco(); interior_paint(); concrete(); asphalt(); vinyl_tile(); ceiling_tile(); wood(); fabric(); slatwall(); ground(); grass()
    sign_quintero(); window_vinyl(); neon_open(); posters(); screens(); mural(); street_signs(); sign_meridian(); las_palmas_signs(); detail_graphics(); vignette(); exit_sign(); corkboard(); palm_frond(); guitar_finish()
    pavers(); city_signs(); screens_and_plaque(); water()
    print("textures written to", OUT)
