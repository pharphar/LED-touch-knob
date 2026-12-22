"""Genererer app-ikonerne i src/ui/icons som 96x96 A8-masker (farves med image_recolor i LVGL).

icon_mtg: hjerte med "20" skåret ud. icon_pomodoro: stopur.
Kræver Pillow. Kør: python3 tools/icons/gen_app_icons.py
"""
import math
import pathlib

from PIL import Image, ImageDraw

SIZE, SS = 96, 4  # kantlængde, supersampling
ON, OFF = 255, 0


def s(*v):
    return [round(c * SS) for c in v]


def stroke(d, pts, width, fill):
    """Linje gennem pts med runde ender og samlinger."""
    d.line([tuple(s(*p)) for p in pts], fill=fill, width=round(width * SS))
    r = width / 2
    for x, y in pts:
        d.ellipse(s(x - r, y - r, x + r, y + r), fill=fill)


def mtg(d):
    # Hjertekurve: x i [-16, 16], y (opad) i [-17, ca. 12].
    k = 2.9
    pts = []
    for i in range(360):
        t = math.radians(i)
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append(tuple(s(48 + k * x, 40.5 - k * y)))
    d.polygon(pts, fill=ON)

    # "20" skåret ud: 2-tallet er en bue, en skrå streg og en bundstreg; 0-tallet en oval ring.
    w = 7
    cx, cy, r = 34.0, 30.0, 8.5
    bow = [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))) for a in range(180, 401, 10)]
    stroke(d, bow + [(cx - r, 51.0), (cx + r, 51.0)], w, OFF)
    d.rounded_rectangle(s(49.5, 18.0, 73.5, 54.5), radius=12.0 * SS, fill=OFF)
    d.rounded_rectangle(s(56.5, 25.0, 66.5, 47.5), radius=5.0 * SS, fill=ON)


def pomodoro(d):
    cx, cy, r, w = 48, 54, 39, 8
    d.ellipse(s(cx - r, cy - r, cx + r, cy + r), fill=ON)
    d.ellipse(s(cx - r + w, cy - r + w, cx + r - w, cy + r - w), fill=OFF)
    # Knap foroven.
    d.rectangle(s(43, 9, 53, 18), fill=ON)
    d.rounded_rectangle(s(36, 2, 60, 11), radius=3 * SS, fill=ON)
    # Viser mod kl. 2 og nav.
    stroke(d, [(cx, cy), (cx + 17, cy - 17)], 7, ON)
    d.ellipse(s(cx - 6, cy - 6, cx + 6, cy + 6), fill=ON)


def write(name, draw):
    big = Image.new("L", (SIZE * SS, SIZE * SS), OFF)
    draw(ImageDraw.Draw(big))
    px = big.resize((SIZE, SIZE), Image.Resampling.BOX).tobytes()
    data = ",\n".join(
        "  " + ", ".join(f"0x{v:02X}" for v in px[y * SIZE : (y + 1) * SIZE]) for y in range(SIZE)
    )
    out = f"""// Genereret af tools/icons/gen_app_icons.py. Rediger ikke i hånden.
#include "lvgl.h"

static const uint8_t {name}_map[] = {{
{data}
}};

const lv_image_dsc_t {name} = {{
    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .flags = 0, .w = {SIZE}, .h = {SIZE}, .stride = {SIZE}, .reserved_2 = 0}},
    .data_size = sizeof({name}_map),
    .data = {name}_map,
    .reserved = NULL,
}};
"""
    path = pathlib.Path(__file__).resolve().parents[2] / "src/ui/icons" / f"{name}.c"
    path.write_text(out)
    print("OK:", path)


write("icon_mtg", mtg)
write("icon_pomodoro", pomodoro)
