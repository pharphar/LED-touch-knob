"""Genererer src/ui/img_poison.c: en dråbe som A8-maske (farves med image_recolor i LVGL).

Kør: python3 tools/icons/gen_poison_icon.py
"""
import math
import pathlib

W, H, SS = 22, 28, 4  # bredde, højde, supersampling


def inside(x, y):
    # Dråbe: cirkel forneden og spids opad.
    cx, cy, r = W / 2, H - W / 2 - 0.5, W / 2 - 1
    if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
        return True
    if y < cy:
        top = 1.0
        t = (y - top) / (cy - top)  # 0 ved spidsen, 1 ved cirklens centrum
        if t < 0:
            return False
        half = r * math.sin(t * math.pi / 2) ** 1.2
        return abs(x - cx) <= half
    return False


rows = []
for py in range(H):
    row = []
    for px in range(W):
        n = sum(
            inside(px + (i + 0.5) / SS, py + (j + 0.5) / SS)
            for i in range(SS)
            for j in range(SS)
        )
        row.append(round(255 * n / (SS * SS)))
    rows.append(row)

data = ",\n".join("  " + ", ".join(f"0x{v:02X}" for v in row) for row in rows)
out = f"""// Genereret af tools/icons/gen_poison_icon.py. Rediger ikke i hånden.
#include "lvgl.h"

static const uint8_t img_poison_map[] = {{
{data}
}};

const lv_image_dsc_t img_poison = {{
    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .flags = 0, .w = {W}, .h = {H}, .stride = {W}, .reserved_2 = 0}},
    .data_size = sizeof(img_poison_map),
    .data = img_poison_map,
    .reserved = NULL,
}};
"""
path = pathlib.Path(__file__).resolve().parents[2] / "src/ui/img_poison.c"
path.write_text(out)
print("OK:", path)
