"""Original Cutecore stationery and Pink Pupcore artwork for native XUI."""
from pathlib import Path
import random
import xml.etree.ElementTree as ET

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps


TEXTURES = Path(__file__).resolve().parents[1] / "skins/default/textures"
ART = TEXTURES / "aurexa"
PALETTES = {
    "cutecore": ("#faf3ff", "#e9d9fa", "#8a60ad", "#503267", "#b77fc3", "#fff8eb"),
    "pupcore": ("#fff0e5", "#f6bbc9", "#b75c78", "#683049", "#e57d98", "#fff7ed"),
}
EXTRA_GLYPHS = {
    "aurexa_camera_motion": "view",
    "aurexa_dock": "aurexa_theme",
    "aurexa_help": "aboutland",
    "aurexa_login_background": "snapshot",
    "aurexa_overhead": "chat",
    "aurexa_packer": "build",
    "aurexa_rlv": "preferences",
    "aurexa_shop": "marketplace",
    "aurexa_sounds": "speak",
    "aurexa_sparkles": "aurexa_environment",
    "aurexa_tools": "aurexa_creator",
}


def stamp(name, size=256):
    image = Image.new("RGBA", (256, 256))
    d = ImageDraw.Draw(image)
    if name == "paw":
        d.ellipse((56, 113, 200, 231), fill="#f29ab1", outline="#8b3e59", width=8)
        for x, y, r in ((46, 102, 27), (100, 62, 28), (157, 62, 28), (211, 102, 27)):
            d.ellipse((x-r, y-r, x+r, y+r), fill="#ffccd5", outline="#8b3e59", width=7)
        d.arc((79, 134, 174, 205), 187, 286, fill="#ffe6ed", width=9)
    elif name == "bow":
        for path in [[(119,112),(68,45),(30,48),(18,86),(30,143),(64,163),(117,139)],
                     [(137,112),(188,45),(226,48),(238,86),(226,143),(192,163),(139,139)]]:
            d.polygon(path, fill="#d8b3f3")
            d.line(path + path[:1], fill="#674182", width=9, joint="curve")
        d.polygon([(116,128),(74,151),(55,218),(92,202),(113,230),(133,155),(151,218),(182,195),(208,207),
                   (173,151),(140,127)], fill="#b785d5")
        for x in (37, 152):
            d.arc((x, 67, x+68, 134), 200, 330, fill="#fff3ff", width=7)
        d.rounded_rectangle((106,102,151,150), 15, fill="#f5dafa", outline="#674182", width=8)
    elif name == "puppy":
        for x in (29, 159):
            d.ellipse((x, 70, x+68, 208), fill="#d7876f", outline="#7b4551", width=7)
            d.arc((x+12, 94, x+55, 191), 58, 290, fill="#edb39c", width=7)
        d.rounded_rectangle((84, 161, 171, 234), 25, fill="#f790ad", outline="#7b4551", width=7)
        d.ellipse((54, 40, 202, 200), fill="#fff0db", outline="#7b4551", width=7)
        d.ellipse((58, 56, 118, 141), fill="#edb49a")
        for x in (98, 158):
            d.ellipse((x-7, 113, x+7, 134), fill="#533044")
            d.ellipse((x-4, 115, x+1, 121), fill="#fff6ef")
        for x in (82, 175):
            d.ellipse((x-12, 143, x+12, 154), fill="#f8adbb")
        d.ellipse((107, 138, 149, 170), fill="#fff9eb")
        d.ellipse((119, 140, 137, 152), fill="#68364b")
        d.arc((113, 143, 143, 171), 12, 168, fill="#68364b", width=4)
        d.ellipse((116, 205, 141, 230), fill="#ffe6ac", outline="#93526a", width=4)
    elif name == "letter":
        d.rounded_rectangle((16,48,239,209), 23, fill="#e9d3f8", outline="#70508c", width=7)
        d.polygon([(20,74),(128,155),(235,74),(224,52),(32,52)], fill="#fff5fc")
        d.line([(20,74),(128,155),(235,74)], fill="#9773b8", width=6)
        d.ellipse((103,123,153,173), fill="#ca86b3", outline="#8c4d85", width=5)
        d.ellipse((119,139,137,157), fill="#fff1fa")
    return image.resize((size, size), Image.Resampling.LANCZOS)


def gradient(size, top, bottom):
    ramp = Image.linear_gradient("L").resize(size)
    return ImageOps.colorize(ramp, top, bottom).convert("RGBA")


def silhouette(size, pup, control, inset):
    mask = Image.new("L", (size, size))
    d = ImageDraw.Draw(mask)
    n = size - 1
    if pup:
        radius = int(size * (.21 if control else .16))
        d.rounded_rectangle((inset,inset,n-inset,n-inset), radius, fill=255)
    else:
        cut = int(size * (.105 if control else .145))
        a, b = inset, n-inset
        d.polygon([(a+cut,a),(b-cut,a),(b,a+cut),(b,b-cut),(b-cut,b),(a+cut,b),(a,b-cut),(a,a+cut)], fill=255)
    return mask


def plate(theme, kind, size=128):
    pup = theme == "pupcore"
    light, shade, edge, ink, accent, cream = PALETTES[theme]
    control = kind in ("Control", "Hover", "Selected", "FocusOutline")
    mask = silhouette(size, pup, control, 2)
    inner = mask.filter(ImageFilter.MinFilter(5))
    if kind == "FocusOutline":
        image = Image.new("RGBA", mask.size, ink)
        image.putalpha(ImageChops.subtract(mask, inner))
        return image
    image = Image.new("RGBA", mask.size, edge)
    image.putalpha(mask)
    top, bottom = (light, shade)
    if kind == "Surface":
        top, bottom = cream, light
    elif kind == "Card":
        top, bottom = cream, "#ffe4e8" if pup else "#f1e5fa"
    elif kind == "Selected":
        top, bottom = (("#ffdee7", "#eea2b9") if pup else ("#ebdcff", "#d5b6ef"))
    elif kind == "Hover":
        top, bottom = light, "#ffcad5" if pup else "#e5cdf8"
    fill = gradient(mask.size, top, bottom)
    fill.putalpha(inner)
    image.alpha_composite(fill)
    d = ImageDraw.Draw(image)
    if pup:
        for i in (13, 20, size-23, size-16):
            d.line((i,7,i+3,7), fill=cream, width=2)
            d.line((i,size-8,i+3,size-8), fill=cream, width=2)
        if not control:
            d.arc((7,7,33,33), 180, 272, fill=accent, width=2)
            d.arc((size-34,size-34,size-8,size-8), 0, 92, fill=accent, width=2)
    else:
        for x in (10, size-11):
            for y in (10, size-11):
                d.line((x-4,y,x,y-4,x+4,y,x,y+4,x-4,y), fill=accent, width=1)
        d.line((21, 6, size-22, 6), fill=cream, width=2)
    return image


def wallpaper(theme):
    pup = theme == "pupcore"
    light, shade, edge, ink, accent, cream = PALETTES[theme]
    image = gradient((1920, 1080), light, shade)
    d = ImageDraw.Draw(image)
    rng = random.Random(8)
    if pup:
        for x in range(-200, 2080, 162):
            d.polygon([(x,0),(x+81,0),(x+278,1080),(x+197,1080)], fill="#ffe4dd")
        for x, y, scale in ((1175,553,390),(1538,526,520),(1422,806,452),(1730,792,390)):
            d.ellipse((x,y,x+scale,y+scale), fill="#f2a8bd", outline="#fff3e8", width=10)
        d.rounded_rectangle((1114,114,1798,930), 296, fill="#ffebdf", outline="#c77690", width=7)
        d.rounded_rectangle((1136,136,1776,907), 279, outline="#f1b6c3", width=4)
        image.alpha_composite(stamp("puppy", 685), (1105,123))
        image.alpha_composite(stamp("paw", 218).rotate(-17, resample=Image.Resampling.BICUBIC), (1508,691))
    else:
        for x in range(12, 1920, 32):
            d.line((x,0,x,1080), fill="#e3cfee")
        for y in range(12, 1080, 32):
            d.line((0,y,1920,y), fill="#e3cfee")
        for offset, color in ((20,"#ac84c7"), (0,"#fff9f1")):
            d.rounded_rectangle((1105+offset,149+offset,1808+offset,892+offset), 37, fill=color, outline=edge, width=4)
        for y in range(235, 815, 40):
            d.line((1150,y,1765,y), fill="#ead7ee", width=3)
        for x in range(1144, 1780, 40):
            d.ellipse((x,164,x+14,180), fill="#d9bce8")
        image.alpha_composite(stamp("letter", 638).rotate(8, resample=Image.Resampling.BICUBIC), (1110,172))
        image.alpha_composite(stamp("bow", 318).rotate(-12, resample=Image.Resampling.BICUBIC), (1485,632))
    # Keep the left half calm for native login and Home controls.
    d = ImageDraw.Draw(image)
    for _ in range(65):
        x, y = rng.randrange(25, 1900), rng.randrange(25, 1060)
        if 1040 < x < 1850 and 100 < y < 938:
            continue
        radius = rng.choice((2, 3, 4, 7, 12))
        d.polygon([(x,y-radius),(x+radius//2,y),(x,y+radius),(x-radius//2,y)], fill=cream if pup else "#fff8ff")
    return image


def generate():
    registry = ET.parse(TEXTURES / "textures.xml")
    glyphs = {node.get("name").removeprefix("AurexaGlyph_"): node.get("file_name")
              for node in registry.getroot() if node.get("name", "").startswith("AurexaGlyph_")}
    for theme, palette in PALETTES.items():
        target = ART / theme
        pup = theme == "pupcore"
        light, shade, edge, ink, accent, cream = palette
        mascot = "puppy" if pup else "bow"
        for kind in ("Surface", "Card", "Control", "Hover", "Selected", "FocusOutline"):
            plate(theme, kind).save(target / (kind + ".png"), optimize=True)
        for radio in (False, True):
            for on in (False, True):
                tile = Image.new("RGBA", (64, 64))
                d = ImageDraw.Draw(tile)
                if radio:
                    d.ellipse((4,4,59,59), fill=light, outline=edge, width=4)
                else:
                    d.rounded_rectangle((4,4,59,59), 15 if pup else 8, fill=light, outline=edge, width=4)
                if on:
                    tile.alpha_composite(stamp("paw" if pup else "bow", 40), (12,12))
                tile.save(target / (("Radio" if radio else "Check") + ("On.png" if on else "Off.png")))
        stamp(mascot).save(target / "Emblem.png", optimize=True)
        stamp("paw" if pup else "bow", 128).save(target / "CompassCharm.png", optimize=True)
        for vertical in (False, True):
            panel = plate(theme, "Surface")
            d = ImageDraw.Draw(panel)
            if pup:
                for p in range(11, 118, 7):
                    for rail in (8, 119):
                        seam = (rail,p,rail,p+3) if vertical else (p,rail,p+3,rail)
                        d.line(seam, fill=edge, width=1)
            else:
                for rail in (10, 117):
                    edge_line = (rail,22,rail,105) if vertical else (22,rail,105,rail)
                    d.line(edge_line, fill=accent, width=2)
                ornament = stamp("bow", 17)
                for point in (((55,5), (55,106)) if vertical else ((5,55), (106,55))):
                    panel.alpha_composite(ornament, point)
            panel.save(target / ("DockRailVertical.png" if vertical else "DockRail.png"), optimize=True)
        plate(theme, "Control").save(target / "DockTile.png", optimize=True)
        plate(theme, "FocusOutline").save(target / "DockOutline.png", optimize=True)
        pointer = Image.new("RGBA", (128, 128))
        ImageDraw.Draw(pointer).polygon([(12,18),(116,18),(39,110)], fill=light, outline=edge, width=4)
        pointer.save(target / "SpeechPointer.png")
        for path in sorted(target.glob("Glyph_*.png")):
            name = path.stem.removeprefix("Glyph_")
            source = TEXTURES / glyphs[EXTRA_GLYPHS.get(name, name)]
            glyph = Image.open(source).convert("RGBA")
            glyph = glyph.crop(glyph.getchannel("A").getbbox())
            glyph.thumbnail((141, 141), Image.Resampling.LANCZOS)
            tile = Image.new("RGBA", (256, 256))
            silhouette_ink = Image.new("RGBA", glyph.size, ink)
            silhouette_ink.putalpha(glyph.getchannel("A"))
            tile.alpha_composite(silhouette_ink, ((256-glyph.width)//2, (256-glyph.height)//2-7))
            tile.alpha_composite(stamp("paw" if pup else "bow", 65), (176,176))
            tile.save(path, optimize=True)
        poster = wallpaper(theme)
        poster.convert("RGB").save(target / "Backdrop.png", optimize=True)
        for selected in (False, True):
            preview = ImageOps.fit(poster, (480, 216), method=Image.Resampling.LANCZOS)
            preview.alpha_composite(plate(theme, "Surface").resize((215, 154), Image.Resampling.LANCZOS), (23,30))
            for i in range(3):
                preview.alpha_composite(plate(theme, "Control").resize((49, 37), Image.Resampling.LANCZOS),
                                        (37+i*61,126))
            preview.alpha_composite(stamp(mascot, 111), (68,35))
            if selected:
                ImageDraw.Draw(preview).rounded_rectangle((3,3,476,212), 15, outline=ink, width=6)
            preview.save(target / ("Preview_selected.png" if selected else "Preview.png"), optimize=True)
        for kind in ("Surface", "Card"):
            plate(theme, kind).save(ART / "login70" / f"{theme}_{kind}.png", optimize=True)


if __name__ == "__main__":
    generate()
