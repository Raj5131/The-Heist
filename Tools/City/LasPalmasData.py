"""Las Palmas, Avenida Flores: the street plan and every building on it (data only).

Shared by MakeCityTextures.py (sign images) and BuildLasPalmas.py (geometry and layout).
Coordinates are metres in the Quintero Pawn shop frame (x east along the avenue, y north),
so the pawn shop at x 0..16 stays the anchor of the street.

Building frame: x 0..width along the frontage, y 0..depth into the building, facade at
y = 0 facing the street. North-side buildings face south (-y), south-side ones face north.
Bays list the frontage from left to right as seen from the street:
  store      glass shopfront with a lit shallow interior behind it
  office     opaque reflective glass (closed or private)
  door       solid entry door
  window     punched window
  arch       open arcade arch with a shopfront set back behind it
  garage     roll-up steel door
  boarded    plywood over the opening (hurricane damage)
  ventanita  Cuban coffee service window with a ledge
  wall       plain stucco
"""

# Street geometry (shop frame, metres)
AVENUE_Y = (-15.65, -3.66)          # road between the curbs
NORTH_FACE_Y = 0.0                  # building line, north side
SOUTH_FACE_Y = -19.3                # building line, south side
EXTENT_X = (-160.0, 160.0)
EXTENT_Y = (-52.0, 36.0)
CROSS_STREETS = {"8th St": (-28.0, -16.0), "9th St": (64.0, 76.0)}
SIDEWALK = 3.5

# Signs: id -> (text lines, background RGB, text RGB, style)
SIGNS = {
    "Sign_Mercado": (["MERCADO FLORES", "FRUTAS · CARNES · VIVERES"], (236, 234, 226), (18, 96, 72), "band"),
    "Sign_Botanica": (["BOTÁNICA YEMAYÁ", "VELAS · HIERBAS · CONSULTAS"], (28, 70, 120), (240, 236, 222), "band"),
    "Sign_Gomez": (["GÓMEZ TAX & INSURANCE", "SEGUROS · NOTARY · INCOME TAX"], (240, 240, 236), (24, 40, 74), "band"),
    "Sign_Primos": (["LOS PRIMOS", "BARBERSHOP · WALK-INS"], (14, 14, 16), (236, 228, 210), "band"),
    "Sign_Lavanderia": (["LAVANDERÍA FLORES", "COIN LAUNDRY · OPEN 7AM-10PM"], (24, 110, 150), (250, 250, 246), "band"),
    "Sign_Farmacia": (["FARMACIA DEL PUEBLO", "PHARMACY · RX"], (238, 238, 232), (22, 120, 70), "band"),
    "Sign_FixIt": (["FIX-IT CELL", "REPARACIONES · SCREENS · UNLOCK"], (16, 20, 26), (90, 200, 230), "band"),
    "Sign_Bodega": (["BODEGA LA ESQUINA", "CAFÉ · LOTTO · CERVEZA FRÍA"], (150, 28, 26), (248, 240, 222), "band"),
    "Sign_ForSale": (["FOR SALE", "VARGA DEVELOPMENT GROUP"], (244, 244, 240), (20, 44, 70), "board"),
    "Sign_Panaderia": (["PANADERÍA LA GAVIOTA", "PASTELITOS · PAN CUBANO · CAKES"], (246, 238, 224), (120, 58, 30), "band"),
    "Sign_Marisol": (["CAFÉ MARISOL", "CUBAN COFFEE · VENTANITA · DESAYUNO"], (18, 70, 74), (250, 240, 222), "band"),
    "Sign_Centro": (["CENTRO COMUNITARIO", "LAS PALMAS · DELPHINE RELIEF SITE"], (240, 238, 230), (30, 30, 34), "band"),
    "Sign_Taller": (["TALLER MECÁNICO RUIZ", "BRAKES · A/C · TIRES · SMOG"], (230, 230, 226), (160, 30, 26), "band"),
    "Sign_Apartamentos": (["APARTAMENTOS LAS PALMAS"], (240, 232, 220), (60, 40, 32), "band"),
    "Sign_99Plus": (["99¢ PLUS", "DISCOUNT · HOUSEHOLD · PARTY"], (220, 40, 40), (255, 255, 255), "band"),
    "Sign_Llantas": (["LLANTAS EXPRESS", "NEW & USED TIRES"], (20, 20, 22), (240, 240, 236), "band"),
    "Sign_FloresInn": (["FLORES INN", "WEEKLY RATES · VACANCY"], (30, 60, 110), (248, 248, 244), "band"),
    "Sign_Iglesia": (["IGLESIA DE LA CARIDAD"], (236, 232, 222), (60, 52, 44), "plaque"),
    "Sign_RoadClosed": (["ROAD CLOSED", "FLOOD REPAIR · CALUSA COUNTY PUBLIC WORKS"], (232, 110, 30), (16, 16, 16), "band"),
    "StopSign": (["STOP", "PARE"], (180, 20, 20), (255, 255, 255), "stop"),
}


def bays(*items):
    """('store', 4.0), ... -> list of dicts."""
    return [dict(kind=k, w=w) for k, w in items]


# --------------------------------------------------------------------------- buildings
# x0 = left (west) end of the frontage for north-side buildings, right end... no: for both
# sides x0/x1 are the world x range; the generator mirrors south-side facades.
BUILDINGS = [
    # ---- north side, west block
    dict(id="Mercado", side="N", x0=-158, x1=-128, depth=20, floors=1, wall="Stucco_White", trim="Stucco_Teal",
         parapet="flat", ground=bays(("wall", 1.5), ("store", 5), ("store", 5), ("door", 2.5), ("store", 5), ("store", 5), ("store", 4.5), ("wall", 1.5)),
         signs=[("Sign_Mercado", 0.5, 16.0)], awning=None, roof_ac=3, place="MercadoFlores", place_name="Mercado Flores"),
    dict(id="AptPink", side="N", x0=-126, x1=-104, depth=16, floors=2, wall="Stucco_Pink", trim="Stucco_White",
         parapet="tile", ground=bays(("wall", 1.0), ("arch", 3.5), ("arch", 3.5), ("door", 2.0), ("arch", 3.5), ("arch", 3.5), ("arch", 3.5), ("wall", 1.5)),
         upper=dict(windows=6, shutters=True, balcony=True), signs=[("Sign_Apartamentos", 0.5, 9.0)], awning=None, roof_ac=1),
    dict(id="Botanica", side="N", x0=-102, x1=-88, depth=14, floors=1, wall="Stucco_Sky", trim="Stucco_White",
         parapet="mission", ground=bays(("wall", 1.0), ("store", 4.5), ("door", 2.0), ("store", 5.0), ("wall", 1.5)),
         signs=[("Sign_Botanica", 0.5, 8.0)], awning="Fabric_AwningNavy", roof_ac=1, place="Botanica", place_name="Botánica Yemayá"),
    dict(id="Gomez", side="N", x0=-86, x1=-70, depth=14, floors=1, wall="Stucco_Cream", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.5), ("office", 5.0), ("door", 2.0), ("office", 5.0), ("wall", 2.5)),
         signs=[("Sign_Gomez", 0.5, 10.0)], awning=None, roof_ac=1),
    dict(id="Primos", side="N", x0=-68, x1=-56, depth=14, floors=1, wall="Stucco_Mint", trim="Stucco_White",
         parapet="stepped", ground=bays(("wall", 1.0), ("store", 5.0), ("door", 2.0), ("store", 2.5), ("wall", 1.5)),
         signs=[("Sign_Primos", 0.5, 7.0)], awning="Fabric_AwningRed", roof_ac=1, barber_pole=True),
    # ---- north side, middle block (the pawn shop is x 0..16)
    dict(id="Lavanderia", side="N", x0=31, x1=45, depth=16, floors=1, wall="Stucco_Coral", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.0), ("store", 5.5), ("door", 2.0), ("store", 4.5), ("wall", 1.0)),
         signs=[("Sign_Lavanderia", 0.5, 9.0)], awning=None, roof_ac=2),
    dict(id="Farmacia", side="N", x0=46, x1=60, depth=16, floors=2, wall="Stucco_Mint", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.0), ("store", 5.0), ("door", 2.0), ("store", 4.5), ("door", 1.5)),
         upper=dict(windows=4, shutters=True, balcony=False), signs=[("Sign_Farmacia", 0.5, 9.0)], awning="Fabric_Awning", roof_ac=1),
    # ---- north side, east block (past 9th St)
    dict(id="Arcade", side="N", x0=81, x1=97, depth=14, floors=1, wall="Stucco_Cream", trim="Stucco_Teal",
         parapet="mission", ground=bays(("wall", 0.8), ("arch", 3.6), ("arch", 3.6), ("arch", 3.6), ("arch", 3.6), ("wall", 0.8)),
         signs=[("Sign_FixIt", 4.0, 8.0)], awning=None, roof_ac=1, place="FixItCell", place_name="Fix-It Cell (Kenji's stall)"),
    dict(id="Bodega", side="N", x0=98, x1=112, depth=14, floors=1, wall="Stucco_Pink", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.0), ("store", 4.5), ("door", 2.0), ("garage", 4.5), ("wall", 2.0)),
         signs=[("Sign_Bodega", 0.5, 9.0)], awning="Fabric_AwningRed", roof_ac=1, place="Bodega", place_name="Bodega La Esquina"),
    dict(id="Damaged", side="N", x0=113, x1=129, depth=16, floors=1, wall="Stucco_Peach", trim="Stucco_White",
         parapet="broken", ground=bays(("wall", 1.5), ("boarded", 4.5), ("boarded", 2.0), ("boarded", 4.5), ("wall", 3.5)),
         signs=[("Sign_ForSale", 4.5, 6.0)], awning=None, roof_ac=0, tarp=True),
    dict(id="Panaderia", side="N", x0=130, x1=152, depth=16, floors=2, wall="Stucco_White", trim="Stucco_Coral",
         parapet="tile", ground=bays(("wall", 1.5), ("store", 5.0), ("store", 5.0), ("door", 2.0), ("store", 5.0), ("door", 1.5), ("wall", 2.0)),
         upper=dict(windows=6, shutters=True, balcony=True), signs=[("Sign_Panaderia", 1.0, 14.0)], awning="Fabric_AwningRed", roof_ac=2,
         place="Panaderia", place_name="Panadería La Gaviota"),
    # ---- south side, west block
    dict(id="Iglesia", side="S", x0=-158, x1=-136, depth=26, floors=1, wall="Stucco_White", trim="Stucco_Cream",
         parapet="church", ground=bays(("wall", 5.0), ("arch", 3.0), ("wall", 5.0), ("wall", 5.0), ("wall", 4.0)),
         signs=[("Sign_Iglesia", 6.5, 9.0)], awning=None, roof_ac=0, setback=5.0, place="Iglesia", place_name="Iglesia de la Caridad"),
    dict(id="Taller", side="S", x0=-134, x1=-112, depth=18, floors=1, wall="Stucco_White", trim="Stucco_Teal",
         parapet="flat", ground=bays(("wall", 1.0), ("garage", 6.0), ("garage", 6.0), ("door", 2.0), ("office", 5.0), ("wall", 2.0)),
         signs=[("Sign_Taller", 1.0, 14.0)], awning=None, roof_ac=1, tires=True),
    dict(id="AptCoral", side="S", x0=-110, x1=-84, depth=16, floors=2, wall="Stucco_Coral", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.5), ("window", 3.0), ("door", 2.0), ("window", 3.0), ("window", 3.0), ("door", 2.0), ("window", 3.0), ("window", 3.0), ("wall", 5.5)),
         upper=dict(windows=7, shutters=True, balcony=True), signs=[("Sign_Apartamentos", 8.0, 9.0)], awning=None, roof_ac=2),
    dict(id="Centro", side="S", x0=-82, x1=-58, depth=18, floors=1, wall="Stucco_White", trim="Stucco_Teal",
         parapet="stepped", ground=bays(("wall", 2.0), ("store", 5.0), ("door", 2.5), ("store", 5.0), ("wall", 9.5)),
         signs=[("Sign_Centro", 1.0, 12.0)], awning=None, roof_ac=2, mural=True),
    dict(id="Marisol", side="S", x0=-56, x1=-32, depth=16, floors=1, wall="Stucco_Cream", trim="Stucco_Teal",
         parapet="mission", ground=bays(("wall", 1.5), ("store", 5.0), ("door", 2.0), ("store", 5.0), ("ventanita", 2.5), ("store", 5.0), ("wall", 3.0)),
         signs=[("Sign_Marisol", 3.0, 16.0)], awning="Fabric_AwningRed", roof_ac=2, cafe_tables=True,
         place="CafeMarisol", place_name="Café Marisol"),
    # ---- south side, east block
    dict(id="NinetyNine", side="S", x0=81, x1=105, depth=18, floors=1, wall="Stucco_Sky", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.5), ("store", 5.0), ("store", 5.0), ("door", 2.5), ("store", 5.0), ("store", 3.5), ("wall", 1.5)),
         signs=[("Sign_99Plus", 2.0, 14.0)], awning=None, roof_ac=2),
    dict(id="Llantas", side="S", x0=106, x1=124, depth=16, floors=1, wall="Stucco_Cream", trim="Stucco_Coral",
         parapet="flat", ground=bays(("wall", 1.0), ("garage", 5.5), ("garage", 5.5), ("office", 4.0), ("wall", 2.0)),
         signs=[("Sign_Llantas", 1.0, 12.0)], awning=None, roof_ac=1, tires=True),
    dict(id="FloresInn", side="S", x0=126, x1=158, depth=14, floors=2, wall="Stucco_Pink", trim="Stucco_White",
         parapet="flat", ground=bays(("wall", 1.0), ("office", 4.0), ("door", 1.5)) + bays(*[("window", 2.2), ("door", 1.3)] * 6) + bays(("wall", 2.3)),
         upper=dict(windows=10, shutters=False, balcony=True), signs=[("Sign_FloresInn", 8.0, 14.0)], awning=None, roof_ac=3),
]

# Discoverable places with their trigger boxes are derived from BUILDINGS (entries with "place").

# Detail pass: murals on side walls that face a street or an open lot ("left"/"right" as seen
# from the street), graffiti on others.
SIDE_MURALS = {
    "Primos": ("right", "Mural_NoSeVende"),     # faces the small parking lot, seen from 8th St
    "Farmacia": ("right", "Mural_Turtle"),      # faces 9th St
    "Arcade": ("left", "Mural_Rebuild"),        # faces 9th St from the other side
    "Lavanderia": ("left", "Mural"),            # faces the vacant lot next to the pawn shop
    "Marisol": ("right", "Mural_NoSeVende"),    # faces 8th St on the south side
}
GRAFFITI = {"Damaged": "Graffiti_1", "Llantas": "Graffiti_2", "Taller": "Graffiti_1", "Mercado": "Graffiti_2"}
