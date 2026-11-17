#!/usr/bin/env python3
"""Regenerate native chrome controls; keep bundled generated backdrop. Requires Pillow/numpy."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFilter,ImageChops,ImageFont
import numpy as np,math,xml.etree.ElementTree as E,shutil,json
N=Path(__file__).resolve().parents[1];O=N/'skins/default/textures/aurexa/chrome49';O.mkdir(parents=True,exist_ok=True)
T=json.loads((N/'app_settings/aurexa_theme.json').read_text())['chrome_hearts']
S=3
stops=[(0,105),(.12,246),(.26,155),(.44,250),(.48,255),(.51,67),(.58,134),(.75,236),(1,100)]
def metal(size,base=False):
 w,h=size;y=np.arange(h)/(h-1);v=np.interp(y,[p[0] for p in stops],[p[1] for p in stops]);a=np.zeros((h,w,4),dtype=np.uint8)
 for c in range(3):a[:,:,c]=np.clip(v[:,None]+c*2,0,255)
 a[:,:,3]=255;return Image.fromarray(a)
def rrmask(size,box,radius):
 m=Image.new('L',size);ImageDraw.Draw(m).rounded_rectangle(box,radius,fill=255);return m
def emboss(mask):
 a=metal(mask.size);a.putalpha(mask)
 # Fixed light and shadow edges, not a screen-dependent material.
 inner=mask.filter(ImageFilter.MinFilter(5));edge=ImageChops.subtract(mask,inner)
 highlight=ImageChops.subtract(mask,ImageChops.offset(mask,0,2))
 a.alpha_composite(Image.composite(Image.new('RGBA',mask.size,(255,255,255,240)),Image.new('RGBA',mask.size),highlight));return a
def mark(size,kind='cross'):
 m=Image.new('L',(size,size));d=ImageDraw.Draw(m)
 if kind=='heart':
  points=[]
  for i in range(128):
   t=2*math.pi*i/128;x=16*math.sin(t)**3;y=13*math.cos(t)-5*math.cos(2*t)-2*math.cos(3*t)-math.cos(4*t)
   points.append((size*(.5+x/38),size*(.45-y/38)))
  d.polygon(points,fill=255)
 else:
  arm=[(-.065,.07),(-.065,-.24),(-.15,-.30),(-.18,-.43),(-.055,-.37),(0,-.49),(.055,-.37),(.18,-.43),(.15,-.30),(.065,-.24),(.065,.07)]
  for k in range(4):
   a=k*math.pi/2;d.polygon([(size*(.5+x*math.cos(a)-y*math.sin(a)),size*(.5+x*math.sin(a)+y*math.cos(a))) for x,y in arm],fill=255)
 im=emboss(m);di=ImageDraw.Draw(im);di.ellipse((size*.445,size*.445,size*.555,size*.555),fill=(14,15,19,255),outline=(240,243,247,255),width=max(1,size//80));return im

def tile(role):
 n=384;im=Image.new('RGBA',(n,n));outer=rrmask((n,n),(5,5,n-6,n-6),36);im=emboss(outer);d=ImageDraw.Draw(im)
 dark=tuple(T[role.lower()+'_rgba'][:3])
 d.rounded_rectangle((18,18,n-19,n-19),28,fill=(*dark,255),outline=(3,4,6,255),width=5)
 # Inner bevel and bright narrow lip survive nine-slice stretching.
 d.rounded_rectangle((23,23,n-24,n-24),24,outline=(139,144,154,255),width=2)
 d.line((38,27,n-39,27),fill=(242,245,249,210),width=2)
 d.line((38,n-28,n-39,n-28),fill=(3,4,7,255),width=3)
 if role in ('Surface','Card'):
  for x,y in [(26,26),(n-66,26),(26,n-66),(n-66,n-66)]:
   im.alpha_composite(mark(40),(x,y))
 else:
  for x,y in [(35,35),(n-36,35),(35,n-36),(n-36,n-36)]:
   d.ellipse((x-4,y-4,x+4,y+4),fill=(218,223,231),outline=(7,8,11),width=2)
 return im.resize((128,128),Image.Resampling.LANCZOS)
for role in ['Surface','Card','Control','Hover','Selected']:tile(role).save(O/(role+'.png'))
im=Image.new('RGBA',(128,128));d=ImageDraw.Draw(im);d.rounded_rectangle((2,2,125,125),12,outline=(246,249,255,255),width=2);d.rounded_rectangle((5,5,122,122),10,outline=(121,136,158,170),width=1);im.save(O/'FocusOutline.png')
# Dock: jewelry-like polished edge surrounding black enamel.
n=768;m=rrmask((n,n),(25,25,n-26,n-26),175);im=emboss(m);d=ImageDraw.Draw(im);d.rounded_rectangle((58,58,n-59,n-59),143,fill=(13,14,18),outline=(3,3,5),width=9);d.rounded_rectangle((75,75,n-76,n-76),128,outline=(126,132,145),width=4)
for x,y in [(115,115),(n-116,115),(115,n-116),(n-116,n-116)]:
 d.ellipse((x-13,y-13,x+13,y+13),fill=(211,218,229),outline=(50,53,60),width=3);d.line((x-7,y,x+7,y),fill=(9,10,14),width=3)
im.alpha_composite(mark(100),(334,641));im.resize((256,256),Image.Resampling.LANCZOS).save(O/'DockTile.png')
im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im);d.rounded_rectangle((5,5,250,250),56,outline=(247,250,255),width=3);im.save(O/'DockOutline.png')
mark(512).save(O/'Emblem.png')
for name,on,radio in [('CheckOn',1,0),('CheckOff',0,0),('RadioOn',1,1),('RadioOff',0,1)]:
 im=tile('Control').resize((64,64));d=ImageDraw.Draw(im)
 if radio:
  im=Image.new('RGBA',(64,64));mask=Image.new('L',(64,64));ImageDraw.Draw(mask).ellipse((3,3,60,60),fill=255);im=emboss(mask);d=ImageDraw.Draw(im);d.ellipse((8,8,55,55),fill=(18,19,24))
 if on:
  if radio:im.alpha_composite(mark(36),(14,14))
  else:d.line([(17,32),(28,43),(48,20)],fill=(245,248,255),width=5)
 im.save(O/(name+'.png'))
im=Image.new('RGBA',(64,64));d=ImageDraw.Draw(im);d.polygon([(2,4),(62,4),(32,54)],fill=(194,200,210));d.polygon([(9,4),(55,4),(32,43)],fill=(20,21,26));im.save(O/'SpeechPointer.png')
# Semantic tool icons: polished silver masks, preserve recognition at small sizes.
for p in (N/'skins/default/textures/aurexa/pupcore').glob('Glyph_*.png'):
 mask=Image.open(p).convert('RGBA').getchannel('A');box=mask.getbbox()
 if box:
  crop=mask.crop(box);crop=crop.resize((round(crop.width*180/max(crop.size)),round(crop.height*180/max(crop.size))),Image.Resampling.LANCZOS);mask=Image.new('L',(256,256));mask.paste(crop,((256-crop.width)//2,(256-crop.height)//2))
 im=emboss(mask);im.save(O/p.name)
# Backdrop.png is bundled generated artwork. Preserve it when regenerating controls.
# Redirect ALL chrome roles, including the live gallery thumbnail, to this version.
p=N/'skins/default/textures/textures.xml';tree=E.parse(p);root=tree.getroot()
roles=['Surface','Card','Control','Hover','Selected','FocusOutline','Emblem','DockTile','DockOutline','CheckOn','CheckOff','RadioOn','RadioOff','SpeechPointer']
for node in root:
 name=node.get('name','')
 if name.startswith('AurexaChromeHearts') and name[len('AurexaChromeHearts'):] in roles:
  role=name[len('AurexaChromeHearts'):];node.set('file_name','aurexa/chrome49/'+role+'.png')
  if role in roles[:6]:
   edge=24 if role in ('Surface','Card') else 12
   for key,value in [('left',str(edge)),('bottom',str(edge)),('right',str(128-edge)),('top',str(128-edge))]:node.set('scale.'+key,value)
 if name=='AurexaLogin_chrome_hearts_Backdrop':node.set('file_name','aurexa/chrome49/Backdrop.png')
for node in list(root):
 if node.get('name','').startswith('AurexaChromeHeartsGlyph_'):root.remove(node)
for p2 in O.glob('Glyph_*.png'):E.SubElement(root,'texture',name='AurexaChromeHearts'+p2.stem,file_name='aurexa/chrome49/'+p2.name,preload='true')
E.indent(tree);tree.write(p,encoding='utf-8',xml_declaration=True)
print('Native chrome artwork generated:',len(list(O.glob('*.png'))))
