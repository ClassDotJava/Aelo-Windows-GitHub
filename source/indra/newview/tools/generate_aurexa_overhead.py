"""Original native nine-slice overhead cards. SPDX-License-Identifier: LGPL-2.1-only."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
root=Path(__file__).resolve().parents[1]
out=root/'skins/default/textures/aurexa'
S=4
for name,radius in [('SpeechSurface',14),('NameSurface',18)]:
 im=Image.new('RGBA',(128*S,128*S))
 shadow=Image.new('RGBA',im.size)
 ImageDraw.Draw(shadow).rounded_rectangle((5*S,7*S,123*S,124*S),radius*S,fill=(0,0,0,125))
 im=Image.alpha_composite(im,shadow.filter(ImageFilter.GaussianBlur(3*S)))
 d=ImageDraw.Draw(im)
 d.rounded_rectangle((4*S,4*S,124*S,121*S),radius*S,fill=(20,24,32,255),outline=(255,255,255,53),width=S)
 im.resize((128,128),Image.Resampling.LANCZOS).save(out/(name+'.png'))
im=Image.new('RGBA',(32*S,16*S));d=ImageDraw.Draw(im)
d.polygon([(5*S,0),(27*S,0),(16*S,13*S)],fill=(20,24,32,255))
im.resize((32,16),Image.Resampling.LANCZOS).save(out/'SpeechPointer.png')
p=root/'skins/default/textures/textures.xml';s=p.read_text()
for name in ('SpeechSurface','NameSurface','SpeechPointer'):
 if 'name="Aelo'+name+'"' in s:continue
 scale='' if name=='SpeechPointer' else ' scale.left="24" scale.bottom="24" scale.right="104" scale.top="104"'
 s=s.replace('</textures>',f'  <texture name="Aelo{name}" file_name="aurexa/{name}.png" preload="true"{scale} />\n</textures>')
p.write_text(s)
