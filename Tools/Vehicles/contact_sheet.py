"""Montage the Blender previews into one contact sheet: python3 Tools/Vehicles/contact_sheet.py [suffix A|B|C] [out.png]"""
import os, sys
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import VehicleCatalog as VC
suffix = sys.argv[1] if len(sys.argv) > 1 else "A"
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "Saved", "VehiclePreviews", "Sheet_%s.png" % suffix)
ids = [v["id"] for v in VC.VEHICLES if os.path.exists(os.path.join(ROOT, "Saved", "VehiclePreviews", "%s_%s.png" % (v["id"], suffix)))]
cols = 4
tw, th = 450, 260
rows = (len(ids) + cols - 1) // cols
sheet = Image.new("RGB", (cols * tw, rows * th), (30, 30, 30))
d = ImageDraw.Draw(sheet)
try:
    f = ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", 18)
except OSError:
    f = ImageFont.load_default()
for i, vid in enumerate(ids):
    im = Image.open(os.path.join(ROOT, "Saved", "VehiclePreviews", "%s_%s.png" % (vid, suffix))).convert("RGB").resize((tw, th))
    x, y = (i % cols) * tw, (i // cols) * th
    sheet.paste(im, (x, y))
    d.text((x + 8, y + 6), vid, fill=(255, 255, 255), font=f)
sheet.save(out)
print(out, len(ids))
