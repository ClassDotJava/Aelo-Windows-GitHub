"""Build native XUI assets for Cozy Breeze and Dreem. Requires Pillow.
All art is geometric: ivory coast / white clouds. No avatar imagery.
"""
from pathlib import Path
import re,xml.etree.ElementTree as E
from PIL import Image,ImageDraw
NV=Path(__file__).resolve().parents[1];ROOT=NV.parents[2];T=NV/'skins/default/textures'
PALETTES={'cozy_breeze':((250,246,230),(218,239,229),(196,220,237),(41,99,97)),
          'dreem':((252,224,237),(255,242,248),(232,228,247),(140,66,99))}
from generate_aelo_coastal_materials import scene,widget,material

def main():
 path=T/'textures.xml';text=path.read_text();text=re.sub(r'\n<!-- BEGIN AELO COASTAL -->.*?<!-- END AELO COASTAL -->','',text,flags=re.S)
 source=list(E.fromstring(text));entries=[]
 def register(name,file,scale=False):
  a=dict(name=name,file_name=file,preload='false')
  if scale:a.update({'scale.left':'16','scale.right':'112','scale.bottom':'16','scale.top':'112'})
  entries.append(E.tostring(E.Element('texture',a),encoding='unicode'))
 for key in PALETTES:
  out=T/'aurexa/coastal'/key;out.mkdir(parents=True,exist_ok=True)
  for part in ['Surface','Card','Control','Hover','Selected','DockTile','DockOutline','FocusOutline','CheckOff','CheckOn','RadioOff','RadioOn','SpeechPointer','Effect','Emblem','Ornament']:
   widget(key,part).save(out/(part+'.png'))
  for part in ['Frame','Cradle','Tile','Button']:
   material(key,part).save(out/(part+'.png'))
   if not (out/'IllustratedAtlas.png').is_file():raise RuntimeError('Missing illustrated theme atlas: '+key)
   register('AeloCoastal_'+key+'_'+part,f'aurexa/coastal/{key}/IllustratedAtlas.png')
  scene(key,1536,864).save(out/'Backdrop.png');scene(key,512,160,True).save(out/'Studio.png')
  for e in source:
   name=e.get('name','')
   if 'seaside_reverie' not in name or 'Atelier' in name:continue
   if name.startswith('AurexaPremium_'):part=name.split('seaside_reverie_',1)[1].split('_')[0]
   elif name.startswith('AurexaLogin70_'):part=name.rsplit('_',1)[1]
   elif name.startswith('AurexaStudio70_'):part='Studio'
   elif name.startswith('AurexaEffect69_'):part='Effect'
   elif name.startswith('AurexaOrnament69_'):part='Ornament'
   elif name.startswith('AurexaChat69_'):part='Card'
   elif name.startswith('AurexaDecor_') and any('_'+kind+'_' in name for kind in ['theme','chat','card']):part='Studio' if '_theme_' in name else 'Card'
   else:continue
   register(name.replace('seaside_reverie',key),f'aurexa/coastal/{key}/{part}.png',part in ['Surface','Card','Control','Hover','Selected','DockTile','DockOutline','FocusOutline'])
  preview=ROOT/'Decoration-Shop/previews';preview.mkdir(parents=True,exist_ok=True);scene(key,512,160,True).save(preview/(key+'_theme.png'))
 out=T/'aurexa/coastal';out.mkdir(parents=True,exist_ok=True)
 for part,alpha in [('Outline',220),('Hover',90),('LightOutline',220),('LightHover',90)]:
  im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im);d.rounded_rectangle((8,8,247,247),radius=32,outline=((55,65,78,alpha) if part.startswith('Light') else (225,234,244,alpha)),width=5 if part.endswith('Outline') else 3)
  im.resize((128,128),Image.Resampling.LANCZOS).save(out/('Modern'+part+'.png'));register('AeloModern'+part,'aurexa/coastal/Modern'+part+'.png',True)
 block='\n<!-- BEGIN AELO COASTAL -->\n'+'\n'.join(entries)+'\n<!-- END AELO COASTAL -->\n'
 text=text.replace('</textures>',block+'</textures>');path.write_text(text,encoding='utf-8',newline='\n')
 print('Registered',len(entries),'native texture names.')
if __name__=='__main__':main()
