#!/usr/bin/env python3
"""Native nine-slice candy/chrome surfaces and vector-like theme motifs.
Regenerate after editing the kitty/y2k/kuromi tokens in app_settings/aurexa_theme.json.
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

def kitty():
    im=Image.new('RGBA',(1024,1024));d=ImageDraw.Draw(im)
    pink=(255,100,169,255);line=(93,31,65,255);white=(255,250,253,255)
    # White cat, no mouth; outlined ears, six whiskers, oval eyes and yellow nose.
    d.polygon([(210,398),(195,185),(397,282),(646,282),(840,185),(825,417)],fill=white)
    d.line([(210,398),(195,185),(397,282)],fill=line,width=18,joint='curve')
    d.line([(646,282),(840,185),(825,417)],fill=line,width=18,joint='curve')
    d.ellipse((172,270,857,817),fill=white,outline=line,width=18)
    d.polygon([(208,352),(213,227),(334,285)],fill=white)
    d.ellipse((350,505,398,578),fill=line);d.ellipse((638,505,686,578),fill=line)
    d.ellipse((486,588,551,630),fill=(255,208,69,255),outline=line,width=9)
    for points in [[(110,495),(248,516)],[(92,591),(237,584)],[(119,688),(250,647)],[(786,516),(924,495)],[(797,584),(942,591)],[(784,647),(915,688)]]:
        d.line(points,fill=line,width=18)
    # Bow sits between the right ear and cheek; all geometry scales cleanly.
    d.ellipse((617,208,763,386),fill=pink,outline=line,width=13)
    d.ellipse((765,205,915,385),fill=pink,outline=line,width=13)
    d.ellipse((722,254,809,342),fill=(255,151,198,255),outline=line,width=12)
    return im.resize((256,256),Image.Resampling.LANCZOS)

def skull(d,x,y,size,color,ink):
    # Rounded forehead skull; two eyes and a short three-tooth jaw.
    d.ellipse((x,y,x+size,y+size*.72),fill=color)
    d.rounded_rectangle((x+size*.27,y+size*.45,x+size*.73,y+size),radius=size*.08,fill=color)
    for ex in [.19,.59]:d.ellipse((x+size*ex,y+size*.27,x+size*(ex+.22),y+size*.51),fill=ink)
    for ex in [.42,.58]:d.line((x+size*ex,y+size*.83,x+size*ex,y+size),fill=ink,width=max(1,int(size*.04)))

def kuromi():
    im=Image.new('RGBA',(1024,1024));d=ImageDraw.Draw(im)
    hood=(29,23,40,255);edge=(187,139,230,255);pink=(250,145,198,255);white=(255,248,253,255)
    # Angular jester ears, round bells and a pink skull distinguish the silhouette.
    d.polygon([(230,460),(85,82),(410,255),(620,255),(939,82),(798,460)],fill=hood,outline=edge,width=15)
    d.ellipse((165,224,859,868),fill=hood,outline=edge,width=15)
    for x in [85,939]:d.ellipse((x-45,40,x+45,130),fill=edge,outline=hood,width=10)
    d.ellipse((207,452,817,832),fill=white)
    d.polygon([(209,581),(283,440),(409,479),(512,420),(615,479),(741,440),(815,581)],fill=white)
    skull(d,425,274,174,pink,hood)
    for x in [337,652]:
        d.ellipse((x,576,x+37,647),fill=hood)
    d.line((326,571,365,589),fill=hood,width=12);d.line((652,589,691,571),fill=hood,width=12)
    d.ellipse((487,654,534,681),fill=pink)
    d.arc((466,678,558,733),0,180,fill=hood,width=9)
    for x in [275,708]:d.ellipse((x,669,x+49,688),fill=(252,187,218))
    d.polygon([(395,825),(486,857),(538,857),(629,825),(617,955),(536,906),(488,906),(407,955)],fill=edge,outline=hood,width=10)
    d.ellipse((476,847,549,920),fill=pink,outline=hood,width=10)
    return im.resize((256,256),Image.Resampling.LANCZOS)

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
    if theme=='Kuromi' and control:
        d.rounded_rectangle((4,37,251,251),radius=48,fill=255)
        d.polygon([(9,101),(5,4),(45,38),(210,38),(250,4),(247,101)],fill=255)
    elif theme=='Kuromi':
        d.rounded_rectangle((3,3,252,252),radius=tokens['kuromi']['radius_px']*4,fill=255)
    elif theme=='Kitty' and control:
        d.rounded_rectangle((4,34,251,251),radius=75,fill=255)
        d.polygon([(19,101),(20,4),(46,38),(208,38),(236,4),(238,101)],fill=255)
    elif theme=='Y2K' and control:
        d.rounded_rectangle((4,8,251,247),radius=48,fill=255)
    elif theme=='Kitty':
        d.rounded_rectangle((3,3,252,252),radius=56 if part=='Surface' else 36,fill=255)
    else:
        d.polygon([(22,3),(233,3),(252,22),(252,233),(233,252),(22,252),(3,233),(3,22)],fill=255)
    border=mask.filter(ImageFilter.MinFilter(7))
    rim=Image.new('RGBA',im.size,tuple(tokens['kuromi']['border_rgba']) if theme=='Kuromi' else (209,70,137,255) if theme=='Kitty' else (123,226,249,255));rim.putalpha(mask);im.alpha_composite(rim)
    fill=Image.new('RGBA',im.size);fd=ImageDraw.Draw(fill)
    t=tokens[theme.lower()]
    if theme=='Kuromi':
        key=part.lower() if part in ['Surface','Card','Selected','Hover'] else 'control'
        fd.rectangle((0,0,256,256),fill=tuple(t[key+'_rgba']))
    elif theme=='Kitty':
        color=tuple(t[('hover' if part in ['Hover','Selected'] else 'control' if control else part.lower())+'_rgba'])
        fd.rectangle((0,0,256,256),fill=(255,184,220,255) if part=='Selected' else color)
    else:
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
    if theme=='Kuromi':
        if control:
            # Fixed top-left corner motif leaves the label area clear.
            skull(d,13,12,24,(250,145,198),(29,23,40))
        else:
            star(d,25,22,10,3,(190,149,233))
            star(d,231,232,11,3,(244,170,214))
    elif theme=='Kitty':
        if control:
            for x in [32,224]:d.ellipse((x-4,211,x+4,224),fill=(76,20,56))
            for x,sign in [(8,1),(248,-1)]:
                for y in [188,204]:d.line((x,y,x+sign*16,y+3),fill=(126,38,84),width=3)
            # Bow stays in the fixed upper-right corner of the nine-slice.
            d.ellipse((213,10,229,37),fill=(245,53,140),outline=(160,23,89),width=2)
            d.ellipse((235,10,251,37),fill=(245,53,140),outline=(160,23,89),width=2)
            d.ellipse((226,16,238,30),fill=(255,163,207),outline=(160,23,89),width=2)
        elif part=='Surface':
            # Delicate corner candy dots rather than a busy tiled wallpaper.
            for x,c in [(30,(244,107,174)),(44,(144,214,198)),(58,(232,191,83))]:d.ellipse((x,14,x+5,19),fill=c)
    elif control:
        d.line((38,36,216,36),fill=(180,237,255),width=3)
        d.line((40,222,216,222),fill=(247,83,210) if part in ['Selected','Hover'] else (87,155,195),width=4)
    if part=='FocusOutline':
        # Only the silhouette is drawn over the normal/hover artwork.
        from PIL import ImageChops
        alpha=ImageChops.subtract(mask,mask.filter(ImageFilter.MinFilter(13)))
        im=Image.new('RGBA',im.size,(222,177,255,255) if theme=='Kuromi' else (213,35,123,255) if theme=='Kitty' else (91,237,255,255));im.putalpha(alpha)
    return im.resize((64,64),Image.Resampling.LANCZOS)

def toggle(theme,on,radio):
    im=Image.new('RGBA',(128,128));d=ImageDraw.Draw(im)
    if theme=='Kuromi':
        c=(91,52,122) if on else (36,27,52);edge=(197,154,236)
        if radio:d.ellipse((6,6,121,121),fill=c,outline=edge,width=6)
        else:
            d.rounded_rectangle((6,23,121,121),radius=27,fill=c,outline=edge,width=6)
            d.polygon([(8,48),(5,3),(39,27),(89,27),(123,3),(120,48)],fill=c,outline=edge,width=5)
        if on:d.line((30,65,54,89,96,44),fill=(255,233,250),width=12)
    elif theme=='Kitty':
        c=(241,71,150) if on else (255,235,245);edge=(159,29,92)
        if radio:d.ellipse((7,7,120,120),fill=c,outline=edge,width=6)
        else:
            d.polygon([(8,18),(57,40),(71,40),(120,18),(120,110),(71,88),(57,88),(8,110)],fill=c)
            d.line([(8,18),(57,40),(71,40),(120,18),(120,110),(71,88),(57,88),(8,110),(8,18)],fill=edge,width=5)
            d.ellipse((45,40,83,88),fill=c,outline=edge,width=4)
        if on:d.line((37,64,55,81,91,44),fill='white',width=10)
    else:
        d.rounded_rectangle((5,24,122,103),radius=38,fill=(29,37,59),outline=(174,226,245),width=6)
        d.ellipse((66 if on else 14,34,112 if on else 60,92),fill=(73,238,255) if on else (94,115,147))
    return im.resize((32,32),Image.Resampling.LANCZOS)

entries=[]
def save(name,im,slice=False):
    im.save(out/f'{name}.png')
    attrs={'name':'Aelo'+name,'file_name':f'aurexa/{name}.png','preload':'true'}
    if slice:attrs.update({'scale.left':'12','scale.bottom':'12','scale.right':'52','scale.top':'52'})
    entries.append(ET.Element('texture',attrs))

for theme,emblem in [('Kitty',kitty()),('Y2K',y2k()),('Kuromi',kuromi())]:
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
    else:
        save(theme+'DockTile',emblem)
        # Exact face silhouette, with transparent interior for selected/hover states.
        from PIL import ImageChops
        alpha=emblem.getchannel('A');alpha=ImageChops.subtract(alpha.filter(ImageFilter.MaxFilter(13)),alpha.filter(ImageFilter.MinFilter(3)))
        outline=Image.new('RGBA',(256,256),'white');outline.putalpha(alpha)
    save(theme+'DockOutline',outline)
# Distinct tool badges sit under the face: never replace the action with an
# indistinguishable row of cats. Existing command names and tooltips are retained.
registry=root/'skins/default/textures/textures.xml';tree=ET.parse(registry)
glyphs=[e for e in tree.getroot() if e.get('name','').startswith('AurexaGlyph_')]
for e in glyphs:
    cmd=e.get('name')[len('AurexaGlyph_'):];im=Image.new('RGBA',(256,256))
    face=kitty();bbox=face.getbbox();face=face.crop(bbox);face.thumbnail((238,204),Image.Resampling.LANCZOS);im.alpha_composite(face,((256-face.width)//2,0))
    d=ImageDraw.Draw(im);d.rounded_rectangle((139,152,250,251),radius=35,fill=(142,26,85),outline=(255,194,223),width=5)
    glyph=Image.open(root/'skins/default/textures'/e.get('file_name')).convert('RGBA').resize((99,99),Image.Resampling.LANCZOS)
    im.alpha_composite(glyph,(145,153));save('KittyDock_'+cmd,im)
# Matching selection silhouette for the cropped face plus functional badge.
alpha=im.getchannel('A')
alpha=ImageChops.subtract(alpha.filter(ImageFilter.MaxFilter(13)),alpha.filter(ImageFilter.MinFilter(3)))
outline=Image.new('RGBA',(256,256),'white');outline.putalpha(alpha);save('KittyDockOutline',outline)
for e in glyphs:
    cmd=e.get('name')[len('AurexaGlyph_'):];im=Image.new('RGBA',(256,256))
    face=kuromi();face=face.crop(face.getbbox());face.thumbnail((238,225),Image.Resampling.LANCZOS)
    im.alpha_composite(face,((256-face.width)//2,0))
    d=ImageDraw.Draw(im);d.rounded_rectangle((139,152,250,251),radius=30,fill=(73,42,102),outline=(224,179,249),width=5)
    glyph=Image.open(root/'skins/default/textures'/e.get('file_name')).convert('RGBA').resize((99,99),Image.Resampling.LANCZOS)
    im.alpha_composite(glyph,(145,153));save('KuromiDock_'+cmd,im)
alpha=im.getchannel('A')
alpha=ImageChops.subtract(alpha.filter(ImageFilter.MaxFilter(13)),alpha.filter(ImageFilter.MinFilter(3)))
outline=Image.new('RGBA',(256,256),'white');outline.putalpha(alpha);save('KuromiDockOutline',outline)
nose=Image.new('RGBA',(56,32));nd=ImageDraw.Draw(nose);nd.ellipse((2,2,53,29),fill=(255,203,62),outline=(106,38,72),width=4)
save('KittyNose',nose)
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
