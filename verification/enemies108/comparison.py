"""Write the original captured DS frames into a standalone comparison page."""
from pathlib import Path
from base64 import b64encode
from html import escape
import sys

source = Path(__file__).parent
rows = [
    ('pan2','NyLeve • Brute in the storeroom','Map encounter'),
    ('pan3','NyLeve • Turning toward the column','Map encounter'),
    ('vdoor','Vortex • Two Skaarj at the door','Staged encounter'),
    ('group4','NyLeve • Four enemies indoors','Staged encounter'),
    ('hill5','NyLeve • Five enemies outdoors','Staged encounter'),
]
page = ['''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Unreal DS R108 | Enemy visibility</title>
<style>
*{box-sizing:border-box} body{background:#101615;color:#edf5ee;margin:0 auto;padding:24px;
font:16px/1.5 system-ui,sans-serif;max-width:1100px} h1,h2,p{margin:0 0 8px}h1{font-size:clamp(24px,5vw,36px)}
p,small{color:#b4c7c1}section{border-top:1px solid #35443f;margin-top:24px;padding-top:16px}
h2{font-size:19px}article{display:flex;gap:12px}figure{margin:0;flex:1}
figcaption{background:#20302b;padding:6px 12px;color:#c0cdc9;font-weight:650}
figure:last-child figcaption{color:#74f6ad}div{aspect-ratio:4/3;overflow:hidden}
img{image-rendering:pixelated;width:100%;display:block}
@media(max-width:600px){article{display:block}figure{margin-bottom:10px}body{padding:14px}}
</style><main><h1>Unreal DS • Enemy visibility</h1>
<p>Paired melonDS captures at the same camera positions. Each image shows the original 256 × 192 top screen. Staged encounters use manually placed enemies to stress the renderer.</p>''']
for name,title,label in rows:
    page.append(f'<section><small>{label}</small><h2>{escape(title)}</h2><article>')
    for ver,folder in [('R107','before'),('R108','after')]:
        png=b64encode((source/folder/(name+'.png')).read_bytes()).decode('ascii')
        page.append(f'<figure><figcaption>{ver}</figcaption><div><img alt="{ver} {escape(title)}" src="data:image/png;base64,{png}"></div></figure>')
    page.append('</article></section>')
page.append('</main></html>')
Path(sys.argv[1]).write_text('\n'.join(page),encoding='utf-8')
