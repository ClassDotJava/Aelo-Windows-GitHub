"""Rebuild Aelo native theme assets/defaults. Requires Pillow; no viewer runtime dependency."""
from pathlib import Path
import json, re, xml.etree.ElementTree as E
from PIL import Image, ImageDraw, ImageFilter
root=Path(__file__).resolve().parents[1]
t=json.loads((root/'app_settings/aurexa_theme.json').read_text())
skin=root/'skins/default'; out=skin/'textures/aurexa'
textures=skin/'textures/textures.xml'
specs={'Glass':t['glass_rgba'],'GlassSelected':[255,255,255,255], 'ChromeNeutral':[255,255,255,230],'GlassPressed':[16,16,16,245],
       'GlassDisabled':[55,60,69,160],'GlassLight':t['light_rgba'],'Slot':t['slot_rgba'],
       'SlotHover':[0,0,0,0],'SlotSelected':[0,0,0,0],'HUDChip':[255,255,255,255]}
xml=textures.read_text(); xml=re.sub(r'\n  <!-- BEGIN AELO GLASS -->.*?<!-- END AELO GLASS -->','',xml,flags=re.S)
entries=[]
for name,fill in specs.items():
    size=64; scale=4; bounds=(3*scale,2*scale,60*scale,59*scale); radius=t['radius_px']*scale
    im=Image.new('RGBA',(size*scale,size*scale)); mask=Image.new('L',im.size)
    ImageDraw.Draw(mask).rounded_rectangle((3*scale,4*scale,60*scale,61*scale),radius,fill=round(255*t['shadow_opacity']))
    if name not in ('SlotHover','SlotSelected','HUDChip'):
        im.putalpha(mask.filter(ImageFilter.GaussianBlur(t['shadow_blur_px']*scale)))
    draw=ImageDraw.Draw(im)
    border=(255,255,255,round(255*t['border_opacity']))
    if name in ('Slot','GlassLight'):border=(48,68,92,55)
    if name in ('SlotHover','SlotSelected'):border=(255,255,255,170 if name=='SlotHover' else 255)
    if name=='HUDChip':border=None
    draw.rounded_rectangle(bounds,radius,fill=tuple(fill),outline=border,width=scale*(2 if name=='SlotSelected' else 1))
    im.resize((size,size),Image.Resampling.LANCZOS).save(out/(name+'.png'))
    entries.append(f'  <texture name="Aelo{name}" file_name="aurexa/{name}.png" preload="true" scale.left="12" scale.bottom="12" scale.right="52" scale.top="52" />')
# Crisp single chevron for the flat dropdown controls.
chevron=Image.new('RGBA',(64,64));d=ImageDraw.Draw(chevron)
d.line([(16,24),(32,40),(48,24)],fill=(255,255,255,255),width=6,joint='curve')
chevron.resize((16,16),Image.Resampling.LANCZOS).save(out/'ChevronDown.png')
entries.append('  <texture name="AurexaChevronDown" file_name="aurexa/ChevronDown.png" preload="true" />')
xml=xml.replace('<textures version="101">','<textures version="101">\n  <!-- BEGIN AELO GLASS -->\n'+'\n'.join(entries)+'\n  <!-- END AELO GLASS -->');textures.write_text(xml)
colors=skin/'colors.xml'; xml=colors.read_text();xml=re.sub(r'\n  <!-- BEGIN AELO TOKENS -->.*?<!-- END AELO TOKENS -->','',xml,flags=re.S)
entries=[f'  <color name="{name}" value="'+ ' '.join(map(str,v))+'" />' for name,v in {
 'AurexaText':t['text_rgba'],'AurexaMuted':t['muted_rgba'],'AurexaAccent':t['accent_rgba'],
 **t['category_accents']}.items()]

for name in ('MenuBarBgColor','MenuBarBetaBgColor','MenuBarProjectBgColor','MenuBarTestBgColor','MenuDefaultBgColor','PanelDefaultBackgroundColor','PanelFocusBackgroundColor'):
    xml=re.sub(r'(<color name="'+name+r'" value=")[^"]+', lambda m:m[1]+' '.join(str(v/255) for v in t['glass_rgba']), xml)
xml=xml.replace('</colors>','  <!-- BEGIN AELO TOKENS -->\n'+'\n'.join(entries)+'\n  <!-- END AELO TOKENS -->\n</colors>');colors.write_text(xml)
settings=root/'app_settings/settings.xml';xml=settings.read_text()
for name,typ,value,comment in [
 ('AurexaHoverDuration','F32',t['hover_duration_seconds'],'Floating control transition duration in seconds.'),
 ('AurexaHoverLift','F32',t['hover_lift_px'],'Toolbar hover lift in UI pixels; does not move the hit target.'),
 ('AurexaReducedMotion','Boolean',int(t['reduced_motion']),'Disable floating control motion and fade transitions.'),
 ('AurexaHUDChipOpacity','F32',t['hud_chip_opacity'],'HUD text contrast chip opacity.'),
 ('AurexaHUDOutline','F32',t['hud_outline_px'],'HUD text outline width in UI pixels.')]:
    tag='real' if typ=='F32' else 'integer'
    block=f'<key>{name}</key>\n    <map><key>Comment</key><string>{comment}</string><key>Persist</key><integer>1</integer><key>Type</key><string>{typ}</string><key>Value</key><{tag}>{value}</{tag}></map>'
    pat=r'<key>'+name+r'</key>\s*<map>.*?</map>'
    if re.search(pat,xml,re.S):xml=re.sub(pat,lambda _:block,xml,flags=re.S)
    else:xml=xml.replace('<map>','<map>\n    '+block,1)
xml=re.sub(r'(<key>ToolTipDelay</key>.*?<key>Value</key>\s*<real>).*?(</real>)',lambda m:m[1]+str(t['tooltip_delay_seconds'])+m[2],xml,flags=re.S);settings.write_text(xml)
# Only modify the targeted defaults, preserving hand-authored XML and comments.
for name in ('button','toolbar','tool_tip'):
    p=skin/'xui/en/widgets'/f'{name}.xml';xml=p.read_text()
    xml=re.sub(r'font="SansSerif(?:Small)?"',f'font="{t["font_small"]}"',xml)
    if name=='toolbar':xml=re.sub(r'pad_(left|right|top|bottom|between)="[0-9]+"',lambda m:f'pad_{m[1]}="{t["toolbar_gap_px"]}"' if m.start()<xml.find('<button_panel') else m[0],xml)
    xml=re.sub(r'hover_glow_amount="[.0-9]+"',f'hover_glow_amount="{t["hover_glow"]}"',xml);p.write_text(xml)
print('Generated shared native textures, semantic colors and theme defaults.')

for name in ('floater_aurexa_inventory.xml','floater_aurexa_ao.xml'):
    p=skin/'xui/en'/name;xml=p.read_text()
    xml=re.sub(r'font="SansSerifSmall"',f'font="{t["font_small"]}"',xml)
    xml=re.sub(r'(name="heading"[^>]*?font=")[^"]+',lambda m:m[1]+t['font_heading'],xml)
    p.write_text(xml)
