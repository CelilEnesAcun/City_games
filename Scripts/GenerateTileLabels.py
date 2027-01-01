"""Generate crisp, bold, Turkish UTF-8 transparent PNG tile label plates for City Games.

Outputs 62 RGBA PNGs into %TEMP%/citygames_tile_labels (outside git repo):
  - 22 WorldTour city plates:  T_Label_WT_<idx>.png  (512x256)
  - 22 Europe city plates:     T_Label_EU_<idx>.png  (512x256)
  - 14 Special tile plates:    T_Label_SP_<idx>.png  (512x180)
  -  4 Corner tile plates:     T_Label_CR_<idx>.png  (512x180)
"""

import os
import tempfile
from PIL import Image, ImageDraw, ImageFont

OUT_DIR = os.path.join(tempfile.gettempdir(), "citygames_tile_labels")
os.makedirs(OUT_DIR, exist_ok=True)

FONT_CANDIDATES = [
    r"C:\Windows\Fonts\segoeuib.ttf",
    r"C:\Windows\Fonts\arialbd.ttf",
]
FONT_PATH = next((p for p in FONT_CANDIDATES if os.path.exists(p)), None)
if not FONT_PATH:
    raise FileNotFoundError("No bold TrueType font found (expected segoeuib.ttf or arialbd.ttf).")

# Exact Turkish uppercase helper (i -> İ, ı -> I)
def tr_upper(text: str) -> str:
    # Match BoardGenerator.cpp display casing for non-Turkish city names.
    ascii_upper = {"Buenos Aires", "Rio", "Santiago", "Mumbai", "Chicago", "Paris", "Dubai"}
    if text in ascii_upper:
        return text.upper()
    return text.replace("i", "\u0130").replace("\u0131", "I").upper()

# Exact 22 city tiles (WorldTour) matching Shared/CityTileData.h
WORLD_TOUR_CITIES = [
    (1,  "Kahire",       60),
    (3,  "Kazablanka",   60),
    (6,  "Buenos Aires", 100),
    (8,  "Rio",          100),
    (9,  "Santiago",     120),
    (11, "Bangkok",      140),
    (13, "Mumbai",       140),
    (14, "Seul",         160),
    (16, "Atina",        180),
    (18, "Roma",         180),
    (19, "İstanbul",     200),
    (21, "Sidney",       220),
    (23, "Auckland",     220),
    (24, "Singapur",     240),
    (26, "Toronto",      260),
    (27, "Chicago",      260),
    (29, "New York",     280),
    (31, "Amsterdam",    300),
    (32, "Paris",        300),
    (34, "Londra",       320),
    (37, "Dubai",        350),
    (39, "Tokyo",        400),
]

# Exact 22 city tiles (Europe) matching Shared/CityTileData.h
EUROPE_CITIES = [
    (1,  "Belgrad",   60),
    (3,  "Sofya",     60),
    (6,  "Varşova",   100),
    (8,  "Budapeşte", 100),
    (9,  "Prag",      120),
    (11, "Lizbon",    140),
    (13, "Barselona", 140),
    (14, "Madrid",    160),
    (16, "Atina",     180),
    (18, "Milano",    180),
    (19, "Roma",      200),
    (21, "Kopenhag",  220),
    (23, "Stockholm", 220),
    (24, "Oslo",      240),
    (26, "Viyana",    260),
    (27, "Münih",     260),
    (29, "Berlin",    280),
    (31, "Brüksel",   300),
    (32, "Amsterdam", 300),
    (34, "Paris",     320),
    (37, "Zürih",     350),
    (39, "Londra",    400),
]

# 14 Non-corner special tiles (same labels across WorldTour & Europe)
SPECIAL_TILES = [
    (2,  "TOPLULUK",      None,   (28, 72, 138)),
    (4,  "GELİR VERGİSİ", "$200", (152, 42, 34)),
    (5,  "HAVALİMANI",    "$200", (42, 58, 78)),
    (7,  "ŞANS",          None,   (178, 92, 14)),
    (12, "PLAJ",          "$150", (20, 118, 122)),
    (15, "HAVALİMANI",    "$200", (42, 58, 78)),
    (17, "TOPLULUK",      None,   (28, 72, 138)),
    (22, "ŞANS",          None,   (178, 92, 14)),
    (25, "HAVALİMANI",    "$200", (42, 58, 78)),
    (28, "PLAJ",          "$150", (20, 118, 122)),
    (33, "TOPLULUK",      None,   (28, 72, 138)),
    (35, "HAVALİMANI",    "$200", (42, 58, 78)),
    (36, "ŞANS",          None,   (178, 92, 14)),
    (38, "LÜKS VERGİSİ",  "$100", (152, 42, 34)),
]

# 4 Corner tiles
CORNER_TILES = [
    (0,  "BAŞLA +200",    (22, 112, 62)),
    (10, "HAPİSHANE",     (60, 72, 90)),
    (20, "ÜCRETSİZ PARK", (16, 112, 96)),
    (30, "HAPİSE GİT",    (148, 42, 38)),
]

INK_DARK = (10, 16, 30, 255)
HALO_CREAM = (255, 253, 244, 255)
PILL_BG = (20, 34, 60, 255)
PILL_BORDER = (250, 246, 232, 255)
PRICE_TEXT = (255, 230, 138, 255)


def fit_font(draw: ImageDraw.ImageDraw, text: str, max_w: int, start_size: int, min_size: int = 34, stroke: int = 0):
    for size in range(start_size, min_size - 1, -2):
        font = ImageFont.truetype(FONT_PATH, size)
        bbox = draw.textbbox((0, 0), text, font=font, stroke_width=stroke)
        if (bbox[2] - bbox[0]) <= max_w:
            return font, bbox
    font = ImageFont.truetype(FONT_PATH, min_size)
    return font, draw.textbbox((0, 0), text, font=font, stroke_width=stroke)


def draw_city_plate(name: str, price: int, out_path: str):
    W, H = 512, 256
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    label = tr_upper(name)
    # Use crisp two-line wrapping only for longer two-word names so text stays huge!
    lines = [label]
    if " " in label and len(label) >= 8:
        lines = label.split(" ", 1)

    if len(lines) == 1:
        font, bbox = fit_font(draw, lines[0], W - 28, start_size=92, min_size=50, stroke=6)
        tw = bbox[2] - bbox[0]
        th = bbox[3] - bbox[1]
        tx = (W - tw) * 0.5 - bbox[0]
        ty = 18 - bbox[1] + max(0, (108 - th) * 0.5)
        draw.text((tx, ty), lines[0], font=font, fill=INK_DARK, stroke_width=6, stroke_fill=HALO_CREAM)
    else:
        max_line = max(lines, key=len)
        font, _ = fit_font(draw, max_line, W - 36, start_size=68, min_size=46, stroke=5)
        y_cur = 10
        for line in lines:
            bbox = draw.textbbox((0, 0), line, font=font, stroke_width=5)
            tw = bbox[2] - bbox[0]
            tx = (W - tw) * 0.5 - bbox[0]
            draw.text((tx, y_cur - bbox[1]), line, font=font, fill=INK_DARK, stroke_width=5, stroke_fill=HALO_CREAM)
            y_cur += 62

    # High-contrast rounded price pill (solid opaque alpha so BLEND_MASKED clips cleanly!)
    price_str = f"${price}"
    p_font = ImageFont.truetype(FONT_PATH, 66)
    pb = draw.textbbox((0, 0), price_str, font=p_font)
    pw = pb[2] - pb[0]
    ph = pb[3] - pb[1]
    pill_w = max(210, pw + 66)
    pill_h = 84
    px0 = (W - pill_w) * 0.5
    py0 = H - pill_h - 16
    draw.rounded_rectangle(
        [px0, py0, px0 + pill_w, py0 + pill_h],
        radius=28,
        fill=PILL_BG,
        outline=PILL_BORDER,
        width=5,
    )
    ptx = (W - pw) * 0.5 - pb[0]
    pty = py0 + (pill_h - ph) * 0.5 - pb[1] - 2
    draw.text((ptx, pty), price_str, font=p_font, fill=PRICE_TEXT)

    img.save(out_path, "PNG")


def draw_special_plate(title: str, price_str, badge_rgb, out_path: str):
    W, H = 512, 180
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    bg = (badge_rgb[0], badge_rgb[1], badge_rgb[2], 255)
    # Full solid rounded banner with crisp cream border so it reads instantly from isometric view
    if price_str:
        draw.rounded_rectangle([12, 10, W - 12, H - 10], radius=28, fill=bg, outline=PILL_BORDER, width=6)
        t_font, tb = fit_font(draw, title, W - 64, start_size=62, min_size=40)
        tw = tb[2] - tb[0]
        draw.text(((W - tw) * 0.5 - tb[0], 28 - tb[1]), title, font=t_font, fill=(255, 255, 255, 255))

        p_font = ImageFont.truetype(FONT_PATH, 54)
        pb = draw.textbbox((0, 0), price_str, font=p_font)
        pw = pb[2] - pb[0]
        draw.text(((W - pw) * 0.5 - pb[0], 98 - pb[1]), price_str, font=p_font, fill=PRICE_TEXT)
    else:
        draw.rounded_rectangle([18, 28, W - 18, H - 28], radius=32, fill=bg, outline=PILL_BORDER, width=6)
        t_font, tb = fit_font(draw, title, W - 76, start_size=76, min_size=46)
        tw = tb[2] - tb[0]
        th = tb[3] - tb[1]
        draw.text(((W - tw) * 0.5 - tb[0], (H - th) * 0.5 - tb[1] - 2), title, font=t_font, fill=(255, 255, 255, 255))

    img.save(out_path, "PNG")


def draw_corner_plate(title: str, badge_rgb, out_path: str):
    W, H = 512, 180
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    bg = (badge_rgb[0], badge_rgb[1], badge_rgb[2], 255)
    draw.rounded_rectangle([12, 22, W - 12, H - 22], radius=34, fill=bg, outline=PILL_BORDER, width=7)
    t_font, tb = fit_font(draw, title, W - 64, start_size=68, min_size=42)
    tw = tb[2] - tb[0]
    th = tb[3] - tb[1]
    draw.text(((W - tw) * 0.5 - tb[0], (H - th) * 0.5 - tb[1] - 2), title, font=t_font, fill=(255, 255, 255, 255))
    img.save(out_path, "PNG")


def main():
    count = 0
    for idx, name, price in WORLD_TOUR_CITIES:
        draw_city_plate(name, price, os.path.join(OUT_DIR, f"T_Label_WT_{idx}.png"))
        count += 1
    for idx, name, price in EUROPE_CITIES:
        draw_city_plate(name, price, os.path.join(OUT_DIR, f"T_Label_EU_{idx}.png"))
        count += 1
    for idx, title, price_str, rgb in SPECIAL_TILES:
        draw_special_plate(title, price_str, rgb, os.path.join(OUT_DIR, f"T_Label_SP_{idx}.png"))
        count += 1
    for idx, title, rgb in CORNER_TILES:
        draw_corner_plate(title, rgb, os.path.join(OUT_DIR, f"T_Label_CR_{idx}.png"))
        count += 1
    print(f"Generated {count} crisp tile label PNGs in {OUT_DIR} using {FONT_PATH}")


if __name__ == "__main__":
    main()
