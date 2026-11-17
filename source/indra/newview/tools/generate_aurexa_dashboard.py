#!/usr/bin/env python3
"""Generate original native nine-slice Dashboard assets from shared theme tokens."""
from pathlib import Path
import json
from PIL import Image, ImageDraw
root=Path(__file__).resolve().parents[1]
t=json.loads((root/'app_settings/aurexa_theme.json').read_text())['dashboard']
out=root/'skins/default/textures/aurexa';out.mkdir(exist_ok=True)
for name,color in [('Surface',t['surface_rgba']),('Card',t['card_rgba']),('Control',t['control_rgba']),('Hover',t['hover_rgba']),('Selected',[255,255,255,255])]:
 im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im)
 d.rounded_rectangle((2,2,253,253),radius=t['radius_px']*4,fill=tuple(color),outline=tuple(t['border_rgba']) if name!='Selected' else (255,255,255,255),width=4)
 im.resize((64,64),Image.Resampling.LANCZOS).save(out/f'Dashboard{name}.png')
# An original four-pane Home symbol; the same crisp white alpha art accepts any HUD tint.
im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im)
for x,y in [(42,42),(142,42),(42,142),(142,142)]:
 d.rounded_rectangle((x,y,x+70,y+70),radius=13,outline='white',width=8)
im.save(out/'DashboardHome.png')
print('Generated Dashboard surfaces and Home glyph.')

# White Matte uses the same geometry and scale grids as Dark Matte.
t=json.loads((root/'app_settings/aurexa_theme.json').read_text())['white_matte']
for name,color in [('Surface',t['surface_rgba']),('Card',t['card_rgba']),('Control',t['control_rgba']),('Hover',t['hover_rgba']),('Selected',[255,255,255,255])]:
 im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im)
 d.rounded_rectangle((2,2,253,253),radius=t['radius_px']*4,fill=tuple(color),outline=tuple(t['border_rgba']) if name!='Selected' else (255,255,255,255),width=4)
 im.resize((64,64),Image.Resampling.LANCZOS).save(out/f'WhiteMatte{name}.png')
