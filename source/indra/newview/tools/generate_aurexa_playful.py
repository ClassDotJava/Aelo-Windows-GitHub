#!/usr/bin/env python3
"""Native nine-slice Y2K surfaces and vector-like theme motifs.
Regenerate after editing the y2k tokens in app_settings/aurexa_theme.json.
No web content, animated wallpaper, or extra backdrop-blur passes.
"""
from pathlib import Path
import json, math
from PIL import Image, ImageDraw
root=Path(__file__).resolve().parents[1]
tokens=json.loads((root/'app_settings/aurexa_theme.json').read_text())
out=root/'skins/default/textures/aurexa'
S=4

def surface(t,part,large=False):
    size=256; im=Image.new('RGBA',(size,size)); mask=Image.new('L',im.size)
    md=ImageDraw.Draw(mask);md.rounded_rectangle((3,3,252,252),radius=t['radius_px']*4,fill=255)
    rgb=t[part.lower()+'_rgba'];d=ImageDraw.Draw(im)
    # A quiet vertical sheen survives nine-slice scaling without texture noise.
    for y in range(size):
        sheen=9*(1-y/(size-1)) if part!='Selected' else 0
        c=tuple(min(255,round(v+sheen)) for v in rgb[:3])+(rgb[3],)
        d.line((0,y,255,y),fill=c)
    im.putalpha(mask);d=ImageDraw.Draw(im)
    d.rounded_rectangle((3,3,252,252),radius=t['radius_px']*4,outline=tuple(t['border_rgba']),width=3)
    d.line((48,7,207,7),fill=tuple(t['shine_rgba']),width=2)
    return im if large else im.resize((64,64),Image.Resampling.LANCZOS)


def star(d,cx,cy,outer,inner,color):
    pts=[]
    for n in range(8):
        a=n*math.pi/4-math.pi/2;r=outer if n%2==0 else inner
        pts.append((cx+math.cos(a)*r,cy+math.sin(a)*r))
    d.polygon(pts,fill=color)

def y2k():
    im=Image.new('RGBA',(1024,1024));d=ImageDraw.Draw(im)
    d.ellipse((135,342,905,692),outline=(255,112,223,255),width=25)
    d.ellipse((275,220,755,810),outline=(98,230,255,255),width=13)
    star(d,512,512,300,100,(68,165,219,255));star(d,498,485,268,82,(224,250,255,255))
    star(d,810,225,94,26,(255,156,229,255));star(d,190,746,65,19,(170,244,255,255))
    return im.resize((256,256),Image.Resampling.LANCZOS)

# The two visual languages deliberately use different silhouettes and materials.
from PIL import ImageFilter
import xml.etree.ElementTree as ET

def shape(theme,part):
    im=Image.new('RGBA',(256,256));mask=Image.new('L',im.size);d=ImageDraw.Draw(mask)
    control=part in ['Control','Hover','Selected','FocusOutline']
    if control:
        d.rounded_rectangle((4,8,251,247),radius=48,fill=255)
    else:
        d.polygon([(22,3),(233,3),(252,22),(252,233),(233,252),(22,252),(3,233),(3,22)],fill=255)
    border=mask.filter(ImageFilter.MinFilter(7))
    rim=Image.new('RGBA',im.size,(123,226,249,255));rim.putalpha(mask);im.alpha_composite(rim)
    fill=Image.new('RGBA',im.size);fd=ImageDraw.Draw(fill)
    if True:
        if control:
            # A reflective silver rim surrounds a dark, legible control center.
            for y in range(256):
                if y<30:c=(225-y*3,245-y*2,255-y)
                elif y>224:c=(50+(y-224)*5,75+(y-224)*5,100+(y-224)*5)
                else:
                    base=(44,29,79) if part=='Selected' else (31,45,70) if part=='Hover' else (18,25,43)
                    c=tuple(x+int(10*(1-y/256)) for x in base)
                fd.line((0,y,255,y),fill=tuple(min(255,v) for v in c)+(255,))
        else:
            fd.rectangle((0,0,256,256),fill=(13,18,32,255) if part=='Surface' else (24,31,48,255))
            for x in [12,18,24]:fd.line((x,36,x,220),fill=(60,89,116,255),width=2)
    fill.putalpha(border);im.alpha_composite(fill);d=ImageDraw.Draw(im)
    if control:
        d.line((38,36,216,36),fill=(180,237,255),width=3)
        d.line((40,222,216,222),fill=(247,83,210) if part in ['Selected','Hover'] else (87,155,195),width=4)
    if part=='FocusOutline':
        # Only the silhouette is drawn over the normal/hover artwork.
        from PIL import ImageChops
        alpha=ImageChops.subtract(mask,mask.filter(ImageFilter.MinFilter(13)))
        im=Image.new('RGBA',im.size,(91,237,255,255));im.putalpha(alpha)
    return im.resize((64,64),Image.Resampling.LANCZOS)

def toggle(theme,on,radio):
    im=Image.new('RGBA',(128,128));d=ImageDraw.Draw(im)
    if True:
        d.rounded_rectangle((5,24,122,103),radius=38,fill=(29,37,59),outline=(174,226,245),width=6)
        d.ellipse((66 if on else 14,34,112 if on else 60,92),fill=(73,238,255) if on else (94,115,147))
    return im.resize((32,32),Image.Resampling.LANCZOS)

entries=[]
def save(name,im,slice=False):
    im.save(out/f'{name}.png')
    attrs={'name':'Aelo'+name,'file_name':f'aurexa/{name}.png','preload':'true'}
    if slice:attrs.update({'scale.left':'12','scale.bottom':'12','scale.right':'52','scale.top':'52'})
    entries.append(ET.Element('texture',attrs))

for theme,emblem in [('Y2K',y2k())]:
    for part in ['Surface','Card','Control','Hover','Selected','FocusOutline']:save(theme+part,shape(theme,part),True)
    save(theme+'Emblem',emblem)
    for radio in [False,True]:
        for on in [False,True]:save(theme+('Radio' if radio else 'Check')+('On' if on else 'Off'),toggle(theme,on,radio))
    if theme=='Y2K':
        tile=Image.new('RGBA',(256,256));d=ImageDraw.Draw(tile)
        d.ellipse((4,4,251,251),fill=(19,27,47),outline=(201,241,255),width=7)
        d.arc((13,13,242,242),195,345,fill=(74,222,251),width=10)
        d.arc((18,18,237,237),15,160,fill=(236,77,218),width=5)
        star(d,209,40,18,6,(235,250,255));save(theme+'DockTile',tile)
        outline=Image.new('RGBA',(256,256));d=ImageDraw.Draw(outline);d.ellipse((3,3,252,252),outline='white',width=10)
    save(theme+'DockOutline',outline)
# Preserve unrelated metadata/comments by inserting/replacing only our entries.
s=registry.read_text()
import re
for e in entries:
    row='  '+ET.tostring(e,encoding='unicode')
    pattern=r'^  <texture name="'+re.escape(e.get('name'))+r'"[^\n]+$'
    if re.search(pattern,s,re.M):s=re.sub(pattern,lambda m:row,s,flags=re.M)
    else:s=s.replace('<textures version="101">','<textures version="101">\n'+row)
registry.write_text(s)
print(f'Generated and registered {len(entries)} shaped native assets.')
