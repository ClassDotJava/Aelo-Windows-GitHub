#!/usr/bin/env python3
"""Original Life and Desktop native UI art. Pillow; no external image/font assets.
Edit app_settings/aurexa_theme.json tokens, then run this file.
SPDX-License-Identifier: LGPL-2.1-only
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import json, re
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'skins/default/textures/aurexa'
TOKENS=json.loads((ROOT/'app_settings/aurexa_theme.json').read_text())
S=4
records=[]
def save(prefix,name,image,scale=False):
 image.resize((image.width//S,image.height//S),Image.Resampling.LANCZOS).save(OUT/f'{prefix}{name}.png')
 records.append((prefix+name,scale))
def rounded(size,fill,border,radius,inset=3,shadow=True):
 im=Image.new('RGBA',(size*S,size*S))
 if shadow:
  sh=Image.new('RGBA',im.size);d=ImageDraw.Draw(sh)
  d.rounded_rectangle((inset*S,(inset+2)*S,(size-inset)*S,(size-inset+1)*S),radius=radius*S,fill=(20,37,60,40))
  im=sh.filter(ImageFilter.GaussianBlur(1.8*S))
 d=ImageDraw.Draw(im)
 d.rounded_rectangle((inset*S,inset*S,(size-inset)*S,(size-inset-1)*S),radius=radius*S,fill=tuple(fill),outline=tuple(border),width=S)
 return im
for style,prefix in [('sims','Sims'),('macos','MacOS')]:
 t=TOKENS[style]
 for name,key in [('Surface','surface_rgba'),('Card','card_rgba'),('Control','control_rgba'),('Hover','hover_rgba'),('Selected',None)]:
  radius=t['radius_px'] if name in ('Surface','Card') else 10
  fill=t[key] if key else [255,255,255,255]
  im=rounded(64,fill,t['border_rgba'] if key else [255,255,255,255],radius)
  save(prefix,name,im,True)
 im=rounded(64,[0,0,0,0],[255,255,255,255],12,shadow=False)
 save(prefix,'FocusOutline',im,True)
 for name,outline in [('DockTile',False),('DockOutline',True)]:
  fill=[0,0,0,0] if outline else t['dock_rgba']
  border=[255,255,255,255] if outline else t['border_rgba']
  im=rounded(256,fill,border,112 if style=='sims' else 64,inset=10,shadow=not outline)
  save(prefix,name,im)
 for name,on,radio in [('CheckOff',False,False),('CheckOn',True,False),('RadioOff',False,True),('RadioOn',True,True)]:
  im=Image.new('RGBA',(32*S,32*S));d=ImageDraw.Draw(im)
  box=(2*S,2*S,30*S,30*S)
  d.rounded_rectangle(box,radius=(14 if radio else 7)*S,fill=tuple(t['accent_rgba'] if on else [255,255,255,255]),outline=(100,119,137,255),width=S)
  ink=(20,46,27,255) if style=='sims' else (255,255,255,255)
  if on:
   if radio:d.ellipse((10*S,10*S,22*S,22*S),fill=ink)
   else:d.line([(8*S,16*S),(14*S,22*S),(25*S,10*S)],fill=ink,width=3*S,joint='curve')
  save(prefix,name,im)
 # An original faceted life marker and a four-pane desktop emblem.
 im=Image.new('RGBA',(256*S,256*S));d=ImageDraw.Draw(im)
 if style=='sims':
  for points,fill in [([(128,12),(47,112),(128,243)],(53,139,36,255)), ([(128,12),(209,112),(128,243)],(131,219,50,255)), ([(128,12),(128,112),(47,112)],(181,244,97,255)), ([(128,112),(209,112),(128,243)],(82,179,31,255))]:
   d.polygon([(x*S,y*S) for x,y in points],fill=fill)
 else:
  for x,y,color in [(32,32,(58,146,241)),(137,32,(115,176,249)),(32,137,(152,187,237)),(137,137,(90,126,214))]:
   d.rounded_rectangle((x*S,y*S,(x+87)*S,(y+87)*S),radius=20*S,fill=color)
 save(prefix,'Emblem',im)
p=ROOT/'skins/default/textures/textures.xml';s=p.read_text()
s=re.sub(r'^\s*<texture name="Aelo(?:Sims|MacOS)[^\n]+\n','',s,flags=re.M)
lines=[]
for name,scale in records:
 grid=' scale.left="24" scale.bottom="24" scale.right="40" scale.top="40"' if scale else ''
 lines.append(f'  <texture name="Aelo{name}" file_name="aurexa/{name}.png"{grid} />')
p.write_text(s.replace('</textures>','\n'.join(lines)+'\n</textures>'))
print('Generated',len(records),'original native Life and Desktop textures.')
