"""Original Aelo icon artwork. Pillow only; 256px assets, supersampled paths.
SPDX-License-Identifier: LGPL-2.1-only
"""
from pathlib import Path
import colorsys, math, xml.etree.ElementTree as E
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'skins/default/textures/aurexa/dock'
OUT.mkdir(parents=True, exist_ok=True)
N = 512

def icon(name, hue, glyph_only=False):
    im = Image.new('RGBA', (N, N))
    if not glyph_only:
        mask = Image.new('L', im.size)
        ImageDraw.Draw(mask).rounded_rectangle((28, 28, 484, 484), 108, fill=255)
        grad = Image.new('RGBA', im.size)
        d = ImageDraw.Draw(grad)
        for y in range(N):
            c = tuple(round(v*255) for v in colorsys.hsv_to_rgb(hue, .57+.18*y/N, .94-.27*y/N))
            d.line((0,y,N,y), fill=(*c,255))
        im.paste(grad, mask=mask)
        d = ImageDraw.Draw(im)
        d.rounded_rectangle((29,29,483,483),108,outline=(255,255,255,85),width=3)
    d = ImageDraw.Draw(im)
    white=(255,255,255,245)
    def line(points,w=20):
        p=[(round(x*8),round(y*8)) for x,y in points]
        d.line(p,fill=white,width=w,joint='curve')
        for x,y in (p[0],p[-1]):d.ellipse((x-w/2,y-w/2,x+w/2,y+w/2),fill=white)
    def box(rect,r=5,fill=None):d.rounded_rectangle(tuple(int(v*8) for v in rect),r*8,fill=fill,outline=white,width=20)
    def circle(x,y,r,fill=None):d.ellipse(((x-r)*8,(y-r)*8,(x+r)*8,(y+r)*8),fill=fill,outline=white,width=20)
    if name in ('inventory','places'):
        line([(15,25),(15,20),(27,20),(32,25),(49,25),(49,45),(15,45),(15,25)])
        line([(15,29),(49,29)])
    elif name in ('chat','aurexa_nearby','speak','voice'):
        if name in ('chat','aurexa_nearby'):
            box((14,18,50,42),8);line([(24,42),(21,49),(34,42)])
            if name=='aurexa_nearby':
                line([(24,35),(39,23)],24);line([(36,21),(41,26)],15)
            else:
                for x in (23,32,41):circle(x,30,1.2,white)
        else:
            box((26,15,38,36),6);line([(20,30),(20,36),(24,41),(32,43),(40,41),(44,36),(44,30)]);line([(32,44),(32,50)]);line([(25,50),(39,50)])
    elif name in ('people','profile','avatar'):
        circle(32,24,7);line([(18,47),(20,39),(25,35),(39,35),(44,39),(46,47)])
        if name=='people':circle(16,26,4);circle(48,26,4)
    elif name in ('appearance','marketplace','marketplacelistings'):
        if name=='appearance':line([(24,18),(18,20),(12,30),(21,34),(22,47),(42,47),(43,34),(52,30),(46,20),(40,18),(36,24),(28,24),(24,18)])
        else:box((17,24,47,48),4);line([(25,24),(25,19),(29,15),(35,15),(39,19),(39,24)])
    elif name in ('map','minimap','destinations','compass','aboutland'):
        if name in ('map','minimap','aboutland'):
            line([(14,20),(26,16),(38,22),(50,18),(50,44),(38,48),(26,42),(14,46),(14,20)]);line([(26,16),(26,42)]);line([(38,22),(38,48)])
        else:circle(32,32,19);d.polygon([(39*8,19*8),(35*8,35*8),(24*8,45*8),(28*8,29*8)],fill=white)
    elif name in ('search',):circle(28,28,12);line([(37,37),(48,48)],24)
    elif name in ('snapshot','360capture','view'):
        if name=='view':line([(12,32),(21,22),(32,18),(43,22),(52,32),(43,42),(32,46),(21,42),(12,32)]);circle(32,32,7)
        else:box((13,23,51,46),5);line([(22,23),(26,17),(38,17),(42,23)]);circle(32,34,8)
    elif name in ('aurexa_ao','aurexa_ao_settings','move','gestures'):
        circle(34,16,4,white);line([(32,24),(26,34),(38,37),(43,48)]);line([(32,25),(42,30),(49,24)]);line([(29,28),(20,27),(15,34)]);line([(27,35),(22,45),(15,48)])
    elif name in ('preferences','aurexa_theme'):
        for x,y in [(20,25),(32,39),(44,23)]:line([(x,16),(x,48)]);circle(x,y,4,white)
    elif name in ('performance','gridstatus'):line([(14,40),(21,40),(26,24),(33,46),(39,17),(44,32),(51,32)])
    elif name in ('picks',):
        pts=[((32+19*math.sin(i*math.pi/5)*(1 if i%2==0 else .45))*8,(32-19*math.cos(i*math.pi/5)*(1 if i%2==0 else .45))*8) for i in range(10)]
        d.polygon(pts,fill=white)
    elif name in ('myenvironments','aurexa_environment'):circle(32,32,10);[line([(32+15*math.cos(a),32+15*math.sin(a)),(32+21*math.cos(a),32+21*math.sin(a))],16) for a in [i*math.pi/4 for i in range(8)]]
    elif name=='reporter':line([(32,14),(51,48),(13,48),(32,14)]);line([(32,26),(32,35)]);circle(32,41,1,white)
    else:line([(32,14),(49,24),(49,43),(32,52),(15,43),(15,24),(32,14)]);line([(15,24),(32,34),(49,24)]);line([(32,34),(32,52)])
    if glyph_only:
        shadow=Image.new('RGBA',im.size,(0,0,0,0))
        shadow.putalpha(im.getchannel('A').filter(ImageFilter.GaussianBlur(5)))
        im=Image.alpha_composite(shadow,im)
    im.resize((256,256),Image.Resampling.LANCZOS).save(OUT/(('glyph_' if glyph_only else '')+name+'.png'))

commands=E.parse(ROOT/'app_settings/commands.xml').getroot()
names=[e.get('name') for e in commands]
for i,name in enumerate(names):
    icon(name,(.57+i*.083)%1)
    icon(name,(.57+i*.083)%1,True)
# Neutral tiles are tinted at runtime; the white glyph is a separate layer.
for glass in (False,True):
    tile=Image.new('RGBA',(512,512));d=ImageDraw.Draw(tile)
    d.rounded_rectangle((28,28,484,484),108,fill=(255,255,255,120 if glass else 255),outline=(255,255,255,190),width=4)
    tile.resize((256,256),Image.Resampling.LANCZOS).save(OUT/('glass_tile.png' if glass else 'color_tile.png'))
dot=Image.new('RGBA',(64,64));d=ImageDraw.Draw(dot);d.ellipse((8,8,56,56),fill=(255,255,255,255));dot.save(OUT/'notification_dot.png')
tex=ROOT/'skins/default/textures/textures.xml'
s=tex.read_text()
import re
s=re.sub(r'\n  <!-- AELO DOCK ART -->.*?<!-- END AELO DOCK ART -->','',s,flags=re.S)
rows=[f'  <texture name="AurexaDock_{n}" file_name="aurexa/dock/{n}.png" preload="true" />' for n in names]
rows += [f'  <texture name="AurexaGlyph_{n}" file_name="aurexa/dock/glyph_{n}.png" preload="true" />' for n in names]
rows += [f'  <texture name="{key}" file_name="aurexa/dock/{file}.png" preload="true" />' for key,file in [('AurexaDockGlassTile','glass_tile'),('AurexaDockColorTile','color_tile'),('AurexaNotificationDot','notification_dot')]]
s=s.replace('</textures>','  <!-- AELO DOCK ART -->\n'+'\n'.join(rows)+'\n  <!-- END AELO DOCK ART -->\n</textures>');tex.write_text(s)
print('Generated',len(names),'original 256px dock icons.')
