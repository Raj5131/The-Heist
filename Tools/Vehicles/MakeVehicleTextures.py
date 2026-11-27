"""Vehicle textures (numpy + PIL only; every logo and name is original to the game).

  python3 Tools/Vehicles/MakeVehicleTextures.py

Writes ArtSource/Vehicles/Textures:
  T_Badge_<Make>.png        512 maker badge (chrome emblem on the maker's colour, round)
  T_CarName_<Id>.png        1024x160 chrome model script with alpha (rear nameplate)
  T_Plate_PortAlamar.png    512x256 licence plate of the (fictional) Calusa County, Florida
  T_CarGrille_<Kind>.png    256 tileable grille patterns: Honey, Mesh, Bars, Egg, Vanes
  T_CarCarbon.png           512 tileable carbon weave (fine: tiles every metre in the shader)
  T_CarLogoSheet.png        all 13 badges with names, for review
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import VehicleCatalog as VC  # noqa: E402

OUT = os.path.join(ROOT, "ArtSource", "Vehicles", "Textures")
os.makedirs(OUT, exist_ok=True)


def font(names, size):
    for n in names:
        for d in ("/System/Library/Fonts/Supplemental/", "/System/Library/Fonts/", "/Library/Fonts/"):
            if os.path.exists(d + n):
                try:
                    return ImageFont.truetype(d + n, size)
                except OSError:
                    pass
    return ImageFont.load_default()


BOLD = ["Futura.ttc", "Avenir Next.ttc", "HelveticaNeue.ttc", "Helvetica.ttc"]
SERIF = ["Didot.ttc", "Baskerville.ttc", "Georgia.ttf", "Times.ttc"]
SCRIPT = ["SnellRoundhand.ttc", "Zapfino.ttf", "Apple Chancery.ttf", "Georgia Italic.ttf"]
WIDE = ["Futura.ttc", "Avenir Next Condensed.ttc", "DIN Alternate Bold.ttf", "Helvetica.ttc"]


def chrome(size, light=(250, 250, 252), dark=(120, 124, 130)):
    """A vertical chrome gradient with a bright horizon line."""
    h = size[1]
    y = np.linspace(0, 1, h)[:, None]
    t = np.clip(0.5 + 0.5 * np.cos((y - 0.42) * 7.0), 0, 1) ** 1.5
    t = np.maximum(t, np.exp(-((y - 0.52) / 0.03) ** 2))
    col = np.array(dark)[None, None, :] * (1 - t[..., None]) + np.array(light)[None, None, :] * t[..., None]
    col = np.repeat(col, size[0], axis=1)
    return Image.fromarray(col.astype(np.uint8), "RGB")


def badge(make, info):
    S = 512
    bg = tuple(info["bg"])
    fg = tuple(info["fg"])
    img = Image.new("RGB", (S, S), (20, 20, 22))
    d = ImageDraw.Draw(img)
    # chrome bezel, coloured field
    rim = chrome((S, S)).convert("RGB")
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).ellipse((4, 4, S - 4, S - 4), fill=255)
    img.paste(rim, (0, 0), m)
    d.ellipse((34, 34, S - 34, S - 34), fill=bg)
    # emblem drawn as a mask, then filled with chrome (or the maker's colour)
    em = Image.new("L", (S, S), 0)
    e = ImageDraw.Draw(em)
    c = S / 2
    style = info["logo"]
    f_big = font(BOLD, 230)
    f_serif = font(SERIF, 250)

    def letter(ch, fnt, dy=0, fill=255):
        bb = e.textbbox((0, 0), ch, font=fnt)
        e.text((c - (bb[0] + bb[2]) / 2, c - (bb[1] + bb[3]) / 2 + dy), ch, font=fnt, fill=fill)

    if style == "shield_c":
        e.polygon([(c - 120, 140), (c + 120, 140), (c + 112, 300), (c, 400), (c - 112, 300)], fill=255)
        e.polygon([(c - 96, 162), (c + 96, 162), (c + 90, 292), (c, 372), (c - 90, 292)], fill=0)
        letter("C", font(BOLD, 150), -4)
        star = [(c + (26 if k % 2 == 0 else 11) * math.cos(math.radians(-90 + k * 36)), 330 + (26 if k % 2 == 0 else 11) * math.sin(math.radians(-90 + k * 36))) for k in range(10)]
        e.polygon(star, fill=255)
    elif style == "diamond_m":
        e.polygon([(c, 120), (c + 150, c), (c, S - 120), (c - 150, c)], fill=255)
        e.polygon([(c, 146), (c + 124, c), (c, S - 146), (c - 124, c)], fill=0)
        letter("M", font(SERIF, 150), 4)
    elif style == "hawk_h":
        # a hawk's head in profile: beak, eye, swept crest
        e.polygon([(150, 300), (210, 180), (300, 140), (380, 170), (410, 230), (360, 250), (330, 230), (300, 260), (330, 330), (240, 380), (190, 360)], fill=255)
        e.ellipse((300, 180, 330, 210), fill=0)
        e.polygon([(380, 170), (430, 200), (410, 230)], fill=255)
    elif style == "peak_r":
        e.polygon([(110, 330), (220, 150), (280, 240), (330, 180), (410, 330)], fill=255)
        e.polygon([(220, 150), (248, 196), (192, 196)], fill=0)
        e.rectangle((130, 350, 390, 362), fill=255)
        bb = e.textbbox((0, 0), "R", font=font(BOLD, 90))
        e.text((c - (bb[0] + bb[2]) / 2, 268 - (bb[1] + bb[3]) / 2), "R", font=font(BOLD, 90), fill=0)
    elif style == "wave_circle":
        e.ellipse((116, 116, S - 116, S - 116), outline=255, width=22)
        for k, y0 in enumerate((215, 255, 295)):
            pts = [(150 + x, y0 + 18 * math.sin(x / 34.0 + k)) for x in range(0, 212, 4)]
            e.line(pts, fill=255, width=16)
    elif style == "hex_a":
        hexa = [(c + 150 * math.cos(math.radians(a)), c + 150 * math.sin(math.radians(a))) for a in range(30, 390, 60)]
        e.polygon(hexa, fill=255)
        hexb = [(c + 126 * math.cos(math.radians(a)), c + 126 * math.sin(math.radians(a))) for a in range(30, 390, 60)]
        e.polygon(hexb, fill=0)
        e.polygon([(c, 160), (c + 85, 350), (c + 52, 350), (c, 228), (c - 52, 350), (c - 85, 350)], fill=255)
        e.rectangle((c - 42, 292, c + 42, 310), fill=255)
    elif style == "k_crest":
        e.polygon([(c - 120, 130), (c + 120, 130), (c + 120, 280), (c, 400), (c - 120, 280)], fill=255)
        e.polygon([(c - 100, 150), (c + 100, 150), (c + 100, 272), (c, 374), (c - 100, 272)], fill=0)
        e.rectangle((c - 100, 150, c + 100, 196), fill=110)
        letter("K", font(BOLD, 140), 30)
    elif style == "laurel_v":
        for s in (-1, 1):
            for k in range(8):
                a = math.radians(115 + k * 20)                  # from the bottom up the side
                x, y = c - s * 150 * math.cos(a), c + 150 * math.sin(a) * -1 + 40
                x, y = c + s * 150 * math.sin(math.radians(20 + k * 19)), c + 150 * math.cos(math.radians(20 + k * 19)) - 20
                lf = Image.new("L", (60, 26), 0)
                ImageDraw.Draw(lf).ellipse((0, 0, 59, 25), fill=255)
                lf = lf.rotate(-s * (70 - k * 19), expand=True)
                em.paste(255, (int(x - lf.size[0] / 2), int(y - lf.size[1] / 2)), lf)
        letter("V", font(SERIF, 200), -10)
    elif style == "chevron_a":
        e.polygon([(c, 120), (c + 160, 390), (c + 95, 390), (c, 230), (c - 95, 390), (c - 160, 390)], fill=255)
        e.polygon([(c - 60, 330), (c + 60, 330), (c + 40, 300), (c - 40, 300)], fill=255)
    elif style == "flame_shield":
        e.polygon([(c - 120, 140), (c + 120, 140), (c + 120, 290), (c, 400), (c - 120, 290)], fill=255)
        e.polygon([(c - 102, 158), (c + 102, 158), (c + 102, 282), (c, 378), (c - 102, 282)], fill=0)
        e.polygon([(c, 180), (c + 50, 260), (c + 30, 250), (c + 40, 330), (c, 300), (c - 40, 330), (c - 30, 250), (c - 50, 260)], fill=255)
    elif style == "dot_ring_b":
        for k in range(24):
            a = 2 * math.pi * k / 24
            x, y = c + 160 * math.cos(a), c + 160 * math.sin(a)
            e.ellipse((x - 9, y - 9, x + 9, y + 9), fill=255)
        letter("B", font(SERIF, 210), 4)
    elif style == "star_v":
        for k in range(6):
            a = math.pi / 3 * k
            e.line([(c, c), (c + 165 * math.cos(a), c + 165 * math.sin(a))], fill=255, width=14)
        e.ellipse((c - 95, c - 95, c + 95, c + 95), fill=0)
        letter("V", font(BOLD, 150), 6)
    elif style == "bolt_v":
        e.polygon([(c - 120, 150), (c - 60, 150), (c, 300), (c + 60, 150), (c + 120, 150), (c + 20, 380), (c - 20, 380)], fill=255)
        e.polygon([(c + 10, 190), (c + 60, 190), (c + 25, 260), (c + 55, 260), (c - 10, 350), (c + 5, 280), (c - 25, 280)], fill=0)
    else:
        letter(make[0], f_big)
    emblem = chrome((S, S)) if style != "bolt_v" else Image.new("RGB", (S, S), fg)
    img.paste(emblem, (0, 0), em.point(lambda p: 255 if p > 200 else 0))
    if style == "k_crest":
        img.paste(Image.new("RGB", (S, S), fg), (0, 0), em.point(lambda p: 255 if 80 < p < 140 else 0))
    return img


def nameplate(v):
    W, H = 1024, 160
    txt = v["model"].upper() if v["cls"] in ("Pickup", "Off-road", "SUV", "Luxury SUV", "Crossover", "Hypercar", "Supercar", "Track supercar") else v["model"]
    fnt = font(SCRIPT if v["cls"] in ("Classic muscle", "Roadster", "Grand tourer", "Luxury sedan") else WIDE, 110)
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    bb = d.textbbox((0, 0), txt, font=fnt)
    scale = min(1.0, (W - 40) / max(1, bb[2] - bb[0]))
    if scale < 1.0:
        fnt = font(SCRIPT if v["cls"] in ("Classic muscle", "Roadster", "Grand tourer", "Luxury sedan") else WIDE, int(110 * scale))
        bb = d.textbbox((0, 0), txt, font=fnt)
    d.text(((W - (bb[0] + bb[2])) / 2, (H - (bb[1] + bb[3])) / 2), txt, font=fnt, fill=255)
    col = chrome((W, H))
    out = col.convert("RGBA")
    out.putalpha(m)
    return out


def plate():
    W, H = 512, 256
    img = Image.new("RGB", (W, H), (244, 244, 238))
    d = ImageDraw.Draw(img)
    # a low sun over the bay, in the game's turquoise and deep red
    d.ellipse((196, 70, 316, 190), fill=(244, 190, 160))
    for k in range(5):
        d.rectangle((150, 150 + k * 14, 362, 156 + k * 14), fill=(25, 199, 181))
    d.text((W / 2, 34), "PORT ALAMAR", font=font(BOLD, 34), fill=(163, 18, 31), anchor="mm")
    d.text((W / 2, 140), "PAL 4821", font=font(WIDE, 104), fill=(20, 60, 64), anchor="mm")
    d.text((W / 2, 226), "CALUSA COUNTY", font=font(BOLD, 26), fill=(20, 60, 64), anchor="mm")
    d.rectangle((3, 3, W - 4, H - 4), outline=(40, 40, 40), width=5)
    return img


def tile_pattern(kind):
    S = 256
    img = Image.new("RGB", (S, S), (6, 6, 7))
    d = ImageDraw.Draw(img)
    if kind == "Honey":
        r = 32
        for j in range(-1, 6):
            for i in range(-1, 6):
                cx = i * r * 1.732 + (j % 2) * r * 0.866 + 0
                cy = j * r * 1.5
                pts = [(cx + (r - 5) * math.cos(math.radians(a)), cy + (r - 5) * math.sin(math.radians(a))) for a in range(30, 390, 60)]
                d.polygon(pts, fill=(36, 37, 40))
                pts2 = [(cx + (r - 11) * math.cos(math.radians(a)), cy + (r - 11) * math.sin(math.radians(a))) for a in range(30, 390, 60)]
                d.polygon(pts2, fill=(2, 2, 3))
        img = img.resize((S, S))
    elif kind == "Mesh":
        for k in range(-S, S * 2, 32):
            d.line([(k, 0), (k + S, S)], fill=(44, 45, 48), width=7)
            d.line([(k, S), (k + S, 0)], fill=(44, 45, 48), width=7)
    elif kind == "Bars":
        for y in range(0, S, 64):
            d.rectangle((0, y + 10, S, y + 38), fill=(150, 152, 156))
            d.rectangle((0, y + 10, S, y + 16), fill=(225, 226, 228))
    elif kind == "Egg":
        for y in range(0, S, 64):
            d.rectangle((0, y, S, y + 10), fill=(205, 206, 210))
        for x in range(0, S, 64):
            d.rectangle((x, 0, x + 10, S), fill=(185, 186, 190))
    elif kind == "Vanes":
        for x in range(0, S, 32):
            d.rectangle((x + 8, 0, x + 18, S), fill=(210, 211, 214))
            d.rectangle((x + 8, 0, x + 11, S), fill=(250, 250, 252))
    return img


def carbon():
    S = 512
    n = 64                                    # weave cells per tile: ~1.6 cm cells at one tile per metre
    c = S // n
    y, x = np.mgrid[0:S, 0:S]
    cx, cy = x // c, y // c
    fx, fy = (x % c) / c, (y % c) / c
    warp = ((cx + cy) // 2) % 2 == 0
    sheen = np.where(warp, 0.55 + 0.45 * np.sin(fx * math.pi), 0.55 + 0.45 * np.sin(fy * math.pi))
    v = 10 + 34 * sheen
    img = np.stack([v, v * 1.02, v * 1.08], -1).clip(0, 255).astype(np.uint8)
    return Image.fromarray(img, "RGB")


def decal_sheet(v, badge_img, plate_img):
    """One texture per car: badge (top left), plate (top right), nameplate (middle band), with alpha."""
    S = 1024
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    b = badge_img.convert("RGBA").resize((512, 512))
    m = Image.new("L", (512, 512), 0)
    ImageDraw.Draw(m).ellipse((2, 2, 509, 509), fill=255)
    b.putalpha(m)
    img.paste(b, (0, 0))
    img.paste(plate_img.convert("RGBA").resize((512, 256)), (512, 0))
    img.paste(nameplate(v).resize((1024, 160)), (0, 512))
    return img


def main():
    makers = VC.MAKERS
    sheet = Image.new("RGB", (5 * 300, 3 * 340), (24, 24, 26))
    sd = ImageDraw.Draw(sheet)
    for i, (make, info) in enumerate(makers.items()):
        im = badge(make, info)
        im.save(os.path.join(OUT, "T_Badge_%s.png" % make))
        sheet.paste(im.resize((260, 260)), ((i % 5) * 300 + 20, (i // 5) * 340 + 20))
        sd.text(((i % 5) * 300 + 150, (i // 5) * 340 + 305), make, font=font(BOLD, 26), fill=(240, 240, 240), anchor="mm")
    sheet.save(os.path.join(OUT, "..", "T_CarLogoSheet.png"))
    pl = plate()
    pl.save(os.path.join(OUT, "T_Plate_PortAlamar.png"))
    for v in VC.VEHICLES:
        nameplate(v).save(os.path.join(OUT, "T_CarName_%s.png" % v["id"]))
        decal_sheet(v, badge(v["make"], makers[v["make"]]), pl).save(os.path.join(OUT, "T_CarDecal_%s.png" % v["id"]))
    for k in ("Honey", "Mesh", "Bars", "Egg", "Vanes"):
        tile_pattern(k).save(os.path.join(OUT, "T_CarGrille_%s.png" % k))
    carbon().save(os.path.join(OUT, "T_CarCarbon.png"))
    print("vehicle textures:", len(os.listdir(OUT)))


main()
