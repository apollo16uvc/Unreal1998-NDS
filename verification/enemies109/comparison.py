"""Generate a standalone comparison from unmodified emulator captures."""
from pathlib import Path
from base64 import b64encode
from html import escape
import sys

source = Path(__file__).parent
rows = [
    ('pan2','NyLeve • Storeroom Brute','Map encounter',
     'The new 160-polygon step keeps the lower legs and feet distinct when the 246-polygon mesh is too expensive.',
     (142,78,3),('88 polygons','160 polygons')),
    ('group4','NyLeve • Four enemies indoors','Staged encounter',
     'Compare the arms and torsos. Both frames spend 344 polygons on the four enemies. The revised meshes use more vertices to preserve skin seams.',
     (133,63,1.8),('Four low-detail models','Four low-detail models')),
    ('vdoor','Vortex • Two Skaarj at the door','Staged encounter',
     'One Skaarj uses the original full model. The other uses the revised 378-polygon mesh. Look at the shoulders, hands and waist.',
     (128,84,1.1),('676 + 378 polygons','676 + 378 polygons')),
    ('near','NyLeve • Around the corner','Map encounter',
     'The wall obscures part of the Brute in both views. The exposed limb now has a more distinct outline. Angular edges remain visible at this distance.',
     (153,66,1.45),('88 polygons','160 polygons')),
    ('hill5','NyLeve • Five enemies on the ridge','Staged encounter',
     'The renderer fits one compact mesh and four low-detail meshes in the new frame. All five enemies fit in both builds.',
     (132,68,1.25),('454 polygons','480 polygons')),
]
page = ['''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Unreal DS R109 | Enemy mesh comparison</title>
<style>
*{box-sizing:border-box} body{background:#101615;color:#edf5ee;margin:0 auto;padding:24px;
font:16px/1.5 system-ui,sans-serif;max-width:1100px} h1,h2,p{margin:0 0 8px}h1{font-size:clamp(24px,5vw,36px)}
p,small{color:#b4c7c1}section{border-top:1px solid #35443f;margin-top:24px;padding-top:16px}
h2{font-size:20px}article{display:flex;gap:12px}figure{margin:0;flex:1}
figcaption{background:#20302b;padding:6px 12px;color:#c0cdc9;font-weight:650}
figure:last-child figcaption{color:#74f6ad}div{aspect-ratio:4/3;overflow:hidden}
img{image-rendering:pixelated;width:100%;display:block;transform-origin:top left}
input:checked~article img{transform:translate(var(--x),var(--y)) scale(var(--zoom))}
input{accent-color:#74f6ad;cursor:pointer;margin:0 6px 16px 0}
label{cursor:pointer;color:#74f6ad}
@media(max-width:600px){article{display:block}figure{margin-bottom:10px}body{padding:14px}}
</style><main><h1>Unreal DS • R109 enemy models</h1>
<p>Paired melonDS captures use the same camera positions. Toggle the close-up to see each full 256 × 192 top screen. Staged encounters use manually placed enemies to stress the renderer.</p>''']
for name,title,label,description,(x,y,scale),costs in rows:
    checked='checked' if name in ('pan2','group4') else ''
    page.append(f'<section><small>{label}</small><h2>{escape(title)}</h2><p>{escape(description)}</p>'
                f'<input type="checkbox" id="{name}" {checked}><label for="{name}">Close-up</label>'
                f'<article style="--x:{50-x*scale/256*100}%;--y:{25-y*scale/384*100}%;--zoom:{scale}">')
    for (ver,folder),cost in zip([('R108',source.parent/'enemies108'/'after'),('R109',source/'after')],costs):
        png=b64encode((folder/(name+'.png')).read_bytes()).decode('ascii')
        page.append(f'<figure><figcaption>{ver} · {cost}</figcaption><div><img alt="{ver} {escape(title)}" src="data:image/png;base64,{png}"></div></figure>')
    page.append('</article></section>')
page.append('</main></html>')
Path(sys.argv[1]).write_text('\n'.join(page),encoding='utf-8')
