"""Generate original, seamless eight-second ambience. No samples or grid assets.

PCM16 mono, 44100 Hz; deterministic files and content-addressed local UUIDs.
Copyright 2026 Aurexa contributors. SPDX-License-Identifier: CC0-1.0
"""
from pathlib import Path
import hashlib,json,math,struct,uuid,wave

ROOT=Path(__file__).resolve().parents[1]
NAMESPACE=uuid.UUID('ac894511-cea0-4a71-86df-5116c1c95fe6')
def generate(root=ROOT):
    manifest=root/'app_settings/aurexa_theme_manifests.json'
    data=json.loads(manifest.read_text(encoding='utf-8'))
    folder=root/'app_settings/aurexa_audio';folder.mkdir(parents=True,exist_ok=True)
    for index,(key,theme) in enumerate(data['themes'].items()):
        if not theme.get('premium'):continue
        # Each oscillator completes an integer number of periods in eight seconds.
        # Modulation also repeats every eight seconds, including the loop boundary.
        minor=key in ('gothic_eclipse','moonveil','crimson_court','static_hearts')
        notes=(0,3 if minor else 4,7,12)
        frequencies=[round(440*2**((45+index%8+note-69)/12)*8)/8 for note in notes]
        frames=bytearray()
        for sample in range(44100*8):
            t=sample/44100;value=0.
            for voice,f in enumerate(frequencies):
                phase=2*math.pi*f*t+.1*math.sin(2*math.pi*t/8+voice)
                level=(.65+.35*math.cos(2*math.pi*t/8+voice*1.3))/(voice+2)
                value+=level*(math.sin(phase)+.09*math.sin(phase*2))*.11
            frames.extend(struct.pack('<h',round(max(-.8,min(.8,value))*32767)))
        target=folder/('login_'+key+'.wav')
        with wave.open(str(target),'wb') as output:
            output.setparams((1,2,44100,0,'NONE','not compressed'));output.writeframes(frames)
        checksum=hashlib.sha256(target.read_bytes()).hexdigest()
        theme['login']['audio']={'asset':'aurexa_audio/'+target.name,'uuid':str(uuid.uuid5(NAMESPACE,key+checksum)),'gain':.15}
    manifest.write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':generate()
