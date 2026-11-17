"""Original, supersampled material artwork for the two 0.83 premium identities.

All shading is baked into local PNGs. No runtime blur or avatar artwork.
Coordinates for component artwork use a 128px square for native nine-patching.
"""
import math
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path

S = 4
GOLD = (169, 139, 84, 255)
TEAL = (47, 94, 81, 255)
PEARL = (183, 159, 194, 255)
ROSE = (130, 67, 103, 255)


def illustrated_tile(key):
    """Render the same unmodified atlas region used by the native dock."""
    path=Path(__file__).resolve().parents[1]/'skins/default/textures/aurexa/coastal'/key/'IllustratedAtlas.png'
    bounds=(.560,.037,.963,.460) if key=='cozy_breeze' else (.506,.055,.984,.474)
    with Image.open(path) as atlas:
        w,h=atlas.size
        return atlas.crop(tuple(round(v*(w if i%2==0 else h)) for i,v in enumerate(bounds)))


class Canvas:
    def __init__(self):
        self.im = Image.new('RGBA', (128*S, 128*S))
        self.d = ImageDraw.Draw(self.im)

    def line(self, points, fill, width=1):
        self.d.line([(round(x*S), round(y*S)) for x, y in points], fill=fill,
                    width=max(1, round(width*S)), joint='curve')

    def ellipse(self, box, fill=None, outline=None, width=1):
        self.d.ellipse(tuple(round(v*S) for v in box), fill=fill, outline=outline,
                       width=max(1, round(width*S)))

    def polygon(self, points, fill):
        self.d.polygon([(round(x*S), round(y*S)) for x, y in points], fill=fill)

    def finish(self):
        return self.im.resize((128, 128), Image.Resampling.LANCZOS)


def contour(key, inset=5, tile=False):
    l, r = inset, 128-inset
    if key == 'dreem' and tile:
        pts = []
        for i in range(128):
            a = i*math.tau/128
            co, si = math.cos(a), math.sin(a)
            f = .94+.06*math.cos(10*a)
            pts.append((64+(64-inset)*math.copysign(abs(co)**.58, co)*f,
                        64+(64-inset)*math.copysign(abs(si)**.58, si)*f))
        return pts
    pts = []
    # Screen coordinates, clockwise from upper-right.
    for cx, cy, start, radius in [(r, l, -90, 26 if key != 'dreem' else 23),
                                  (r, r, 0, 5 if key != 'dreem' else 23),
                                  (l, r, 90, 5 if key != 'dreem' else 23),
                                  (l, l, 180, 26 if key != 'dreem' else 23)]:
        x = cx-radius if cx == r else cx+radius
        y = cy+radius if cy == l else cy-radius
        for j in range(17):
            a = math.radians(start+j*90/16)
            pts.append((x+radius*math.cos(a), y+radius*math.sin(a)))
    return pts


def gradient(size, stops):
    im = Image.new('RGBA', size); d = ImageDraw.Draw(im)
    for y in range(size[1]):
        t = y/max(1, size[1]-1)*(len(stops)-1)
        a = min(int(t), len(stops)-2); f = t-a
        col = tuple(round(stops[a][j]*(1-f)+stops[a+1][j]*f) for j in range(3))
        d.line((0, y, size[0], y), fill=col+(255,))
    return im


def fill_material(c, points, stops):
    mask = Image.new('L', c.im.size)
    ImageDraw.Draw(mask).polygon([(round(x*S), round(y*S)) for x, y in points], fill=255)
    c.im.paste(gradient(c.im.size, stops), (0, 0), mask)


def pearl(c, x, y, r=1.6, gold=False):
    c.ellipse((x-r, y-r, x+r, y+r), (174, 143, 90, 255) if gold else (179, 156, 191, 255))
    c.ellipse((x-r+.4, y-r+.3, x+r-.4, y+r-.5), (250, 235, 194, 255) if gold else (255, 253, 255, 255))
    c.ellipse((x-r+.6, y-r+.4, x+.2, y+.1), (255, 255, 255, 255))


def sparkle(c, x, y, r=4, color=PEARL):
    c.polygon([(x, y-r), (x+1, y-1), (x+r, y), (x+1, y+1),
               (x, y+r), (x-1, y+1), (x-r, y), (x-1, y-1)], color)
    c.line([(x, y-r/2), (x, y+r/2)], (255, 255, 255, 255), .5)


def shell(c, x, y, r=13):
    pts = [(x, y+r*.65)]
    for j in range(33):
        a = math.pi+j*math.pi/32
        rr = r*(.94+.06*math.cos(j*math.pi/2))
        pts.append((x+rr*math.cos(a), y+rr*math.sin(a)))
    c.polygon(pts, (241, 223, 179, 255))
    c.line(pts+[pts[0]], GOLD, .9)
    for j in range(9):
        a = math.pi+j*math.pi/8
        c.line([(x, y+r*.6), (x+r*.86*math.cos(a), y+r*.86*math.sin(a))],
               (255, 251, 227, 255) if j % 2 else (184, 157, 104, 255), .7)
    pearl(c, x, y+r*.58, 2.4, True)


def small_cloud(c, x, y, w=25):
    for xx, yy, r in [(x-w*.27, y, w*.22), (x, y-w*.13, w*.28), (x+w*.26, y, w*.23)]:
        c.ellipse((xx-r, yy-r*.7, xx+r, yy+r*.7), (211, 204, 230, 255))
        c.ellipse((xx-r, yy-r*.7-1, xx+r, yy+r*.7-1), (255, 255, 255, 255))


def material(key, part):
    c = Canvas(); dream = key == 'dreem'
    if part == 'Frame':
        color = PEARL if dream else GOLD
        for inset, tone, width in [(2, color, .8), (4, (255, 255, 249, 255), .8),
                                   (6, (222, 207, 229, 190) if dream else (194, 179, 138, 180), .5)]:
            pts = contour(key, inset); c.line(pts+[pts[0]], tone, width)
        for x in (17, 111):
            for y in (18, 110):
                if dream:
                    small_cloud(c, x, y, 27)
                    sparkle(c, x+(-6 if x > 64 else 6), y-8, 4)
                    for j in range(3): pearl(c, x+(-j if x > 64 else j)*3, y+9+j*2, 1.1)
                else:
                    shell(c, x, y+3, 12)
                    c.line([(x-10, y+10), (x, y+13), (x+10, y+10)], TEAL, .8)
        # Corner motifs end before the center quarter used for reading areas.
    elif part == 'Cradle':
        pts = contour(key, 3, dream)
        fill_material(c, pts, [(255, 255, 255), (255, 251, 255), (227, 216, 239)] if dream else
                      [(253, 244, 215), (225, 231, 209), (192, 207, 181), (239, 221, 178)])
        c.line(pts+[pts[0]], PEARL if dream else GOLD, 1.5)
        if dream:
            for x in (16, 112):
                small_cloud(c, x, 54, 27)
                c.line([(x, 78), (x, 107)], PEARL, .6)
                sparkle(c, x, 111, 5)
            for x in range(32, 99, 4):pearl(c, x, 117, 1.1)
        else:
            for x in (16, 112):shell(c, x, 72, 13)
            for y in (9, 12, 113, 117):c.line([(28, y), (100, y)], GOLD if y % 2 else (255, 255, 236, 255), .8)
            for x in range(34, 98, 6):c.line([(x, 118), (x+3, 115)], TEAL, .6)
    else:
        tile = part == 'Tile'
        pts = contour(key, 4, dream and tile)
        fill_material(c, pts, [(255, 255, 255), (255, 254, 255), (246, 233, 246), (223, 207, 232)] if dream else
                      [(254, 250, 229), (242, 244, 222), (209, 228, 204), (177, 199, 170)])
        for inset, col, width in [(4, PEARL if dream else GOLD, 1.6),
                                   (6, (255, 255, 255, 255), 1.1),
                                   (8, (226, 209, 232, 255) if dream else (172, 187, 149, 255), .6)]:
            ring = contour(key, inset, dream and tile); c.line(ring+[ring[0]], col, width)
        if tile:
            if dream:
                for x in (16, 112):sparkle(c, x, 27, 4)
                for x in (48, 64, 80):pearl(c, x, 115, 1.6)
            else:
                # Arched veranda key, brass foot and a small shell pediment.
                shell(c, 64, 18, 10)
                for x in (13, 115):
                    c.line([(x, 37), (x, 109)], GOLD, .8)
                    pearl(c, x, 110, 1.7, True)
                c.line([(25, 116), (103, 116)], (249, 233, 192, 255), 1)
        else:
            for x in (13, 115):pearl(c, x, 64, 2, not dream)
    return c.finish()


def widget(key, part):
    if part in ('Frame', 'Cradle', 'Tile', 'Button'):return material(key, part)
    if part in ('Control', 'Hover', 'Selected', 'DockTile'):
        return material(key, 'Tile' if part == 'DockTile' else 'Button')
    c = Canvas(); dream = key == 'dreem'; ink = ROSE if dream else TEAL
    if part in ('Surface', 'Card'):
        fill_material(c, contour(key, 1), [(255, 250, 253), (253, 242, 249)] if dream else
                      [(253, 250, 236), (240, 240, 217)])
        c.line(contour(key, 2)+[contour(key, 2)[0]], PEARL if dream else GOLD, .8)
    elif part in ('DockOutline', 'FocusOutline'):
        pts = contour(key, 3, dream and part == 'DockOutline');c.line(pts+[pts[0]], ink, 2)
    elif part.startswith('Check') or part.startswith('Radio'):
        if part.startswith('Radio'):c.ellipse((18, 18, 110, 110), (255, 254, 248, 255), ink, 4)
        else:
            pts=contour(key, 14);c.polygon(pts,(255, 254, 248, 255));c.line(pts+[pts[0]],ink,4)
        if part.endswith('On'):
            if part.startswith('Radio'):c.ellipse((44,44,84,84),ink)
            else:c.line([(34,62),(56,84),(96,39)],ink,8)
    elif part == 'SpeechPointer':c.polygon([(12,8),(116,8),(64,113)],(255,249,253,255) if dream else (244,244,222,255))
    elif dream:
        small_cloud(c, 64, 66, 96)
        if part != 'Effect':sparkle(c, 95, 36, 9)
    else:
        shell(c, 64, 66, 42)
        for j in range(2):c.line([(x,95+j*9+math.sin(x/20)*3) for x in range(15,114)],TEAL,1.2)
    return c.finish()


def font(n, bold=False):
    for p in [('C:/Windows/Fonts/seguisb.ttf' if bold else 'C:/Windows/Fonts/segoeui.ttf'),
              ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf' if bold else '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf')]:
        if Path(p).exists():return ImageFont.truetype(p,n)
    return ImageFont.load_default(size=n)


def scene(key, w, h, title=False):
    dream = key == 'dreem'
    im = gradient((w,h), [(224,214,245),(250,219,235),(255,244,246)] if dream else
                  [(184,212,215),(219,235,224),(250,244,221)])
    d=ImageDraw.Draw(im)
    if dream:
        # Layered luminous cloud banks. Local baked shading, no scene blur.
        for layer in range(3):
            for j in range(8):
                x=int((j/6-.12)*w);y=int(h*(.80+layer*.07)+math.sin(j*1.7)*h*.055)
                rx=int(w*(.12+layer*.025));ry=int(h*(.09+layer*.018))
                d.ellipse((x-rx,y-ry,x+rx,y+ry),fill=[(230,218,240),(247,236,249),(255,255,255)][layer])
        for j in range(28):
            x=int(w*((j*.618034)%1));y=int(h*(.08+.57*((j*.381966)%1)))
            rr=max(2,int(h*(.003 if j%3 else .008)))
            d.polygon([(x,y-rr),(x+1,y-1),(x+rr,y),(x+1,y+1),(x,y+rr),(x-1,y+1),(x-rr,y),(x-1,y-1)],fill=(255,255,255))
        # Oversized pearl halo and side clouds leave the login center readable.
        d.arc((int(w*.66),int(-h*.20),int(w*1.07),int(h*.55)),20,310,fill=(255,249,255),width=max(2,h//230))
    else:
        # Sunlit shore and a brass conservatory arch: a warm architectural scene,
        # deliberately separate from Seaside Reverie's turquoise wave styling.
        d.ellipse((int(w*.70),int(h*.08),int(w*.88),int(h*.40)),fill=(255,247,210))
        for j,col in enumerate([(125,179,166),(177,207,183),(231,220,184),(250,244,218)]):
            pts=[(0,h),(w,h)]+[(x,int(h*(.60+j*.105)+math.sin(x/w*5+j*.7)*h*.035)) for x in range(w,-1,-3)]
            d.polygon(pts,fill=col)
        for j in range(8):
            yy=h*(.62+j*.018)
            d.line([(x,int(yy+math.sin(x/w*8+j)*h*.008)) for x in range(0,w,3)],fill=(232,243,216),width=max(1,h//450))
        for inset in (int(h*.034),int(h*.044)):
            d.rounded_rectangle((inset,inset,w-inset,h-inset),radius=int(h*.24),outline=(182,157,105),width=max(1,h//430))
        for side in (0,1):
            x=int(w*(.045 if side==0 else .955));base=int(h*.94)
            for j in range(7):
                endx=x+int((1 if side==0 else -1)*w*(.03+j*.006));endy=base-int(h*(.12+j*.035))
                d.line((x,base,endx,endy),fill=(102,133,101),width=max(1,h//300))
                for k in range(3):
                    px=x+(endx-x)*(k+1)/4;py=base+(endy-base)*(k+1)/4
                    d.ellipse((int(px-w*.006),int(py-h*.01),int(px+w*.006),int(py+h*.012)),fill=(150,172,121))
    if title:
        # The catalog thumbnail shows the actual material key, rather than an
        # unrelated illustration. Native login rendering does not contain labels.
        label='Dreem' if dream else 'Cozy Breeze'
        small='CLOUD ATELIER' if dream else 'COASTAL CONSERVATORY'
        ink=(93,58,100) if dream else (36,74,61)
        d=ImageDraw.Draw(im)
        d.text((int(w*.07),int(h*.25)),small,font=font(max(9,int(h*.075)),True),fill=ink)
        d.text((int(w*.065),int(h*.36)),label,font=font(max(20,int(h*.25)),True),fill=ink)
        # Material tile at the right is generated from the native dock resource.
        tile=illustrated_tile(key).resize((int(h*.70),int(h*.70)),Image.Resampling.LANCZOS)
        im.alpha_composite(tile,(int(w*.76),int(h*.15)))
    return im
