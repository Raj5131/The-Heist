"""Draw the Port Alamar planning map (Docs/PortAlamar_Map.png) from the district table.

City frame: metres from the city centre, x east, y north. 1 px = 1 m.
Run: python3 Tools/City/MakeCityMap.py
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "Docs", "PortAlamar_Map.png")
X0, X1, Y0, Y1 = -1300, 1300, -1050, 1050
W, H = X1 - X0, Y1 - Y0
img = Image.new("RGB", (W, H), (40, 92, 120))
d = ImageDraw.Draw(img)
F = "/System/Library/Fonts/Supplemental/"
big, mid, small = ImageFont.truetype(F + "Arial Black.ttf", 34), ImageFont.truetype(F + "Arial Bold.ttf", 22), ImageFont.truetype(F + "Arial.ttf", 17)


def px(x, y):
    return (x - X0, Y1 - y)


def rect(x0, y0, x1, y1, fill, outline=None, width=1):
    a, b = px(x0, y1), px(x1, y0)
    d.rectangle((a[0], a[1], b[0], b[1]), fill=fill, outline=outline, width=width)


def label(x, y, text, font=mid, fill=(245, 245, 240)):
    l, t, r, b = d.textbbox((0, 0), text, font=font)
    p = px(x, y)
    d.text((p[0] - (r - l) / 2, p[1] - (b - t) / 2), text, font=font, fill=fill)


def poi(x, y, text, star=False):
    p = px(x, y)
    rr = 11 if star else 7
    d.ellipse((p[0] - rr, p[1] - rr, p[0] + rr, p[1] + rr), fill=(250, 250, 250) if not star else (230, 70, 60), outline=(20, 20, 20), width=2)
    d.text((p[0] + 14, p[1] - 10), text, font=small, fill=(20, 20, 24))


rect(-1300, -1050, 1300, 1050, (40, 92, 120))                   # Gulf / bay
rect(-950, -700, -700, 900, (226, 214, 176))                     # Gulf Strand barrier island
rect(-580, -950, 1300, 1050, (204, 200, 186))                    # mainland
rect(1200, -950, 1300, 1050, (120, 150, 96))                     # Glades edge
districts = [
    ("BAYFRONT", (-580, -100, -50, 600), (190, 196, 206)),
    ("MERIDIAN SHORES", (-580, 600, -100, 950), (214, 206, 186)),
    ("LAS PALMAS", (-50, -250, 500, 450), (226, 196, 170)),
    ("ROUTE 19", (500, -950, 700, 950), (212, 210, 200)),
    ("SEABREEZE", (700, -300, 1200, 950), (198, 214, 186)),
    ("HARBOR DISTRICT", (-580, -950, 500, -250), (186, 186, 186)),
    ("GULF STRAND", (-950, -700, -700, 900), (226, 214, 176)),
]
for name, (x0, y0, x1, y1), col in districts:
    rect(x0, y0, x1, y1, col, outline=(90, 90, 90), width=2)
    label((x0 + x1) / 2, (y0 + y1) / 2 + 60, name, big, (60, 60, 66))
# Seabreeze canals
for y in (-150, 150, 450, 750):
    rect(760, y, 1180, y + 22, (60, 120, 150))
# Roads
road = (70, 70, 74)
for y0, y1, x0, x1 in ((-8, 8, -580, 1200), (-480, -464, -580, 500), (392, 408, -580, 700), (792, 808, -580, 1200)):
    rect(x0, y0, x1, y1, road)
for x0, x1, y0, y1 in ((592, 608, -950, 950), (-60, -44, -950, 950), (240, 252, -250, 450), (-320, -306, -950, 950), (-770, -758, -700, 900)):
    rect(x0, y0, x1, y1, road)
rect(-700, 192, -580, 208, (110, 110, 116))   # causeway
rect(-700, -458, -580, -442, (110, 110, 116))  # south bridge
label(-640, 240, "CAUSEWAY", small, (240, 240, 240))
label(400, -40, "AVENIDA FLORES", mid, (40, 40, 44))
label(600, 980, "ROUTE 19", mid, (40, 40, 40))
# Points of interest
for x, y, t, star in ((180, 20, "Quintero Pawn & Loan (START)", True), (130, -25, "Cafe Marisol", False), (300, 60, "Kenji's phone stall", False),
                      (620, 40, "Sunstop gas station", False), (650, 300, "Palm Court Motor Inn", False), (640, -600, "County impound", False),
                      (560, -120, "Gator Burger", False), (650, 640, "Seabreeze Plaza (strip mall)", False),
                      (-500, 250, "MERIDIAN PAVILION (heist)", True), (-300, 320, "Calusa Trust tower", False), (-200, 100, "City Hall", False),
                      (-520, 470, "Bayfront Park", False), (-400, 780, "Meridian Shores site office", False),
                      (-450, -520, "Marina", False), (-250, -800, "Navarro Salvage (abandoned)", False), (100, -760, "Container port", False),
                      (-100, -420, "Fish market", False), (260, -450, "Sentinel Gulf HQ", False),
                      (-830, 150, "Alamar Pier", False), (-830, -300, "Art deco hotels", False), (950, 300, "Canal homes", False)):
    poi(x, y, t, star)
label(-1130, 0, "GULF OF MEXICO", big, (220, 235, 245))
label(1250, 600, "TO THE GLADES", small, (30, 40, 20))
label(-1100, -950, "TO ISLA CORAL", small, (220, 235, 245))
# Scale bar and grid note
rect(-1250, -1020, -1050, -1010, (250, 250, 250))
d.text(px(-1250, -990), "200 m", font=small, fill=(250, 250, 250))
img = img.resize((W // 2, H // 2), Image.LANCZOS)
img.save(OUT)
print("map", OUT, img.size)
