"""Render the original theme cursor packs at each native cursor size. Requires Pillow."""
from pathlib import Path
import json
import struct

from PIL import Image, ImageDraw

from generate_aelo_appearance_assets import ROOT, SIZES, CURSORS, cur_image


# Body, contrast edge, ornament color, arrow silhouette, ornament.
PACKS = {
    "dashboard": ("e4e8ed", "22252c", "717985", "blade", "bar"),
    "white_matte": ("fffaf2", "39352f", "a29683", "fold", "fold"),
    "modern": ("d9ebff", "20394f", "6594ba", "blade", "grid"),
    "glass": ("bcf4fa", "1c455d", "5fbcce", "sail", "bubble"),
    "y2k": ("d5f8ff", "34214d", "ef5bb6", "dart", "spark"),
    "sims": ("ddffbc", "245331", "66b749", "sail", "gem"),
    "macos": ("232b38", "f5f8ff", "a7bdf3", "blade", "shine"),
    "lofi": ("ffe3b7", "513328", "a56f4e", "soft", "mug"),
    "windows11": ("eff7ff", "233e68", "408cde", "fold", "grid"),
    "pupcore": ("ffd5da", "762c48", "be4769", "soft", "paw"),
    "cutecore": ("eee2ff", "50316f", "9468b8", "fold", "bow"),
    "night_drive": ("ffe2b2", "412b27", "e58543", "dart", "dial"),
    "porcelain": ("ffefd6", "183c77", "3e6bc0", "fold", "petal"),
    "crimson_court": ("ffbdad", "581b2a", "b73d52", "dart", "gem"),
    "gothic_eclipse": ("422a49", "ffdbf4", "b569a1", "dart", "cross"),
    "lofi_afterhours": ("e9c4a5", "3c283d", "92658e", "soft", "record"),
    "sakura_daydream": ("ffe3e7", "6e3149", "c4648f", "sail", "petal"),
    "velvet_senpai": ("ffccdf", "642446", "b13d79", "soft", "heart"),
    "static_hearts": ("e4b9fb", "45245b", "9d54ca", "fold", "heart"),
    "seaside_reverie": ("dcfff2", "214952", "479f9b", "sail", "wave"),
    "mecha_pulse": ("a6f7fc", "1c3544", "49afbd", "blade", "circuit"),
    "cozy_breeze": ("f7edcf", "3f5a3b", "7da15b", "soft", "leaf"),
    "dreem": ("ddd0fb", "493366", "9c75d7", "sail", "spark"),
    "moonveil": ("f1eeee", "28272f", "82798d", "dart", "moon"),
    "contact_sheet": ("ffdeae", "3f2e28", "a06443", "fold", "film"),
    "glasshouse": ("dfedbd", "233c2e", "547b46", "sail", "leaf"),
    "deep_current": ("a9d7ff", "242452", "696cc9", "sail", "wave"),
    "velvet_hour": ("79263e", "ffdf9d", "c79555", "dart", "gem"),
    "arcade_cabinet": ("55f7f3", "190d32", "ff4db7", "pixel", "token"),
    "paper_district": ("fff1d6", "17378e", "ea5138", "paper_plane", "paper_plane"),
    "sample_room": ("f3e4c4", "28252b", "b7624b", "chalk", "stitch"),
    "night_service": ("ffc454", "202124", "396eac", "signal", "signal"),
    "kitty_hotline": ("ffdbed", "660c37", "e72d73", "soft", "paw"),
    "chromaforge": ("edf2ff", "28223f", "ae8bff", "blade", "shine"),
    "lumen_grove": ("e2ffc7", "183d31", "81d9a2", "sail", "leaf"),
    "sunstone_relay": ("ffedc9", "593c26", "e6a24d", "signal", "dial"),
}

ARROWS = {
    "signal": ((5, 3), (26, 13), (21, 16), (15, 16), (18, 24), (14, 28), (11, 19), (6, 24)),
    "paper_plane": ((5, 3), (29, 11), (18, 15), (13, 27), (10, 16)),
    "chalk": ((5, 3), (26, 15), (24, 20), (12, 27), (7, 24)),
    "blade": ((5, 3), (6, 26), (12, 20), (17, 28), (21, 26), (16, 17), (25, 16)),
    "fold": ((5, 3), (6, 25), (12, 20), (18, 28), (21, 25), (16, 17), (23, 17), (24, 13)),
    "sail": ((5, 3), (7, 25), (12, 20), (17, 28), (21, 26), (17, 18), (26, 14), (15, 11)),
    "soft": ((5, 3), (5, 23), (7, 25), (12, 20), (17, 28), (20, 29), (22, 26), (17, 18), (25, 17), (26, 15)),
    "dart": ((5, 3), (7, 24), (12, 20), (16, 28), (21, 25), (17, 17), (27, 15), (19, 13)),
    "pixel": ((5, 3), (9, 3), (9, 7), (13, 7), (13, 11), (17, 11), (17, 15),
              (21, 15), (21, 19), (15, 19), (15, 22), (19, 22), (19, 27), (15, 27),
              (15, 23), (11, 23), (11, 19), (5, 23)),
}


def render(role, size, pack):
    fill, outline, accent = ("#" + color for color in pack[:3])
    shape, motif = pack[3:]
    points = ARROWS[shape] if role == "pointer" else CURSORS[role][0]
    scale = 8
    image = Image.new("RGBA", (32 * scale,) * 2)
    draw = ImageDraw.Draw(image)

    def polygon(vertices, color, edge=None, width=0):
        vertices = [(round(x * scale), round(y * scale)) for x, y in vertices]
        draw.polygon(vertices, fill=color)
        if edge:
            draw.line(vertices + vertices[:1], fill=edge, width=round(width * scale), joint="curve")

    def line(vertices, color, width=1):
        draw.line([(round(x * scale), round(y * scale)) for x, y in vertices], fill=color,
                  width=round(width * scale), joint="curve")

    def circle(x, y, radius, color, edge=None):
        box = tuple(round(v * scale) for v in (x - radius, y - radius, x + radius, y + radius))
        draw.ellipse(box, fill=color, outline=edge, width=scale)

    # Preserve the native hit point and contrast against both sky and dark panels.
    polygon(points, fill, "#ffffff", 3)
    polygon(points, fill, outline, 1.7)
    if role in ("pointer", "hand"):
        x, y = (26, 24) if role == "pointer" else (26, 22)
        circle(x, y, 4.7, fill, outline)
        if motif == "paper_plane":
            if role == "pointer":
                polygon(((5, 3), (10, 16), (13, 24), (16, 14)), accent)
                line(((5, 3), (16, 14), (27, 11)), outline, .9)
            else:
                polygon(((x - 3, y - 2), (x + 3, y - 1), (x, y + 3)), accent)
        elif motif == "stitch":
            for dx in (-2.2, 0, 2.2):
                line(((x + dx, y - 1.2), (x + dx, y + 1.2)), accent, 1)
        elif motif == "signal":
            circle(x, y, 2.8, outline)
            circle(x, y, 1.7, accent)
        elif motif == "paw":
            circle(x, y + 1.1, 1.5, accent)
            for dx, dy in ((-2.3, -.4), (-.8, -1.9), (.9, -1.9), (2.4, -.4)):
                circle(x + dx, y + dy, .75, accent)
        elif motif == "bow":
            polygon(((x - 3, y - 2), (x, y - .5), (x + 3, y - 2), (x + 3, y + 2),
                     (x, y + .5), (x - 3, y + 2)), accent)
            circle(x, y, .85, outline)
        elif motif in ("gem", "shine", "spark"):
            polygon(((x, y - 3.3), (x + 1, y - 1), (x + 3, y), (x + 1, y + 1),
                     (x, y + 3.3), (x - 1, y + 1), (x - 3, y), (x - 1, y - 1)), accent)
        elif motif in ("wave", "circuit", "fold", "bar"):
            line(((x - 3, y + 1), (x - 1, y - 1.6), (x + 1, y + .6), (x + 3, y - 1)), accent, 1.4)
        elif motif in ("grid", "film"):
            for dx in (-1.6, 1.6):
                for dy in (-1.5, 1.5):
                    polygon(((x+dx-.8, y+dy-.8), (x+dx+.8, y+dy-.8),
                             (x+dx+.8, y+dy+.8), (x+dx-.8, y+dy+.8)), accent)
        elif motif == "cross":
            line(((x, y - 3), (x, y + 3)), accent, 1.4)
            line(((x - 2.8, y), (x + 2.8, y)), accent, 1.4)
        elif motif == "moon":
            circle(x, y, 2.8, accent)
            circle(x + 1.6, y - 1.1, 2.35, fill)
        elif motif in ("leaf", "petal"):
            polygon(((x - 2.6, y + 2.5), (x - 2.2, y - .4), (x + 2.7, y - 2.6),
                     (x + 1.9, y + 1.1), (x - .5, y + 2.4)), accent)
        elif motif == "heart":
            circle(x - 1.4, y - .8, 1.55, accent)
            circle(x + 1.4, y - .8, 1.55, accent)
            polygon(((x - 2.8, y - .2), (x + 2.8, y - .2), (x, y + 3)), accent)
        elif motif == "mug":
            polygon(((x - 2.6, y - 1.2), (x + 1.7, y - 1.2),
                     (x + 1.2, y + 2), (x - 1.9, y + 2)), accent)
            line(((x + 1.5, y - .8), (x + 3, y - .7), (x + 2.6, y + 1), (x + 1.4, y + 1)), accent)
        else:
            circle(x, y, 2.6, accent)
            circle(x, y, 1, fill)
            if motif == "dial":
                line(((x, y), (x + 2, y - 2)), outline)
    return image.resize((size, size), Image.Resampling.LANCZOS)


def generate(only=None):
    manifest = json.loads((ROOT / "app_settings/aurexa_theme_manifests.json").read_text(encoding="utf-8"))
    # The two default appearances use Aelo's stock cursor; these premiums load
    # their own pointers from the reference artwork at the current OS size.
    bundled = set(manifest["themes"]) - {"aelo_daylight", "aelo_midnight", "ink_mischief", "pixel_blush", "koi_garden"}
    if set(PACKS) != bundled | {"arcade_cabinet", "paper_district", "sample_room", "night_service", "kitty_hotline"}:
        raise ValueError("Every theme in the manifest needs a cursor pack")
    registry = ["// Generated by tools/generate_aelo_theme_cursors.py."]
    for theme, pack in PACKS.items():
        for role, (_, hotspot) in list(CURSORS.items())[:9]:
            name = f"{theme}_{role}"
            filename = f"aelo_theme_{name}.cur"
            registry.append(f'AELO_THEME_{name.upper()} CURSOR "{filename}"')
            if only and theme not in only:
                continue
            directory, payloads = [], []
            offset = 6 + 16 * len(SIZES)
            for size in SIZES:
                image = render(role, size, pack)
                image.save(ROOT / "cursors_mac" / f"aelo_{name}_{size}.png", optimize=True)
                data = cur_image(image.tobytes(), size)
                x, y = (coordinate * size // 32 for coordinate in hotspot)
                directory.append(struct.pack("<BBBBHHII", size, size, 0, 0, x, y, len(data), offset))
                payloads.append(data)
                offset += len(data)
            (ROOT / "res" / filename).write_bytes(struct.pack("<HHH", 0, 2, len(SIZES))
                                                   + b"".join(directory + payloads))
    (ROOT / "res/aelo_theme_cursors.rc").write_text("\n".join(registry) + "\n", encoding="ascii")


if __name__ == "__main__":
    import sys
    generate(set(sys.argv[1:]))
