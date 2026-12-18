"""Summarize paired renderer ablations without treating missing geometry as speed."""
import csv,json,math,pathlib,statistics,struct,subprocess
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from PIL import Image,ImageDraw,ImageFont

root=pathlib.Path(__file__).resolve().parents[1];b=root/'build/render-matrix'
names=['none','lod','culling','both'];labels={'none':'Neither','lod':'LOD only','culling':'Culling only','both':'Culling + LOD'}
data={n:json.loads((b/n/'results.json').read_text()) for n in names};manifests={n:json.loads((b/n/'manifest.json').read_text()) for n in names}
assert all(len(r)==36 for r in data.values())
raw=(root/'build/campaign/vortex/Vortex2.uds').read_bytes();words=struct.unpack_from('<32I',raw);chunks={}
for i in range(words[3]):
 k,o,n,s=struct.unpack_from('<4I',raw,128+i*16);chunks[k]=(o,n,s)
o,n,s=chunks[1];tri=np.frombuffer(raw,dtype='<i2',count=n*9,offset=o).reshape(n,3,3).astype(float)
o,_,_=chunks[7];flags=np.frombuffer(raw,dtype='u1',count=n,offset=o)
fourth=tri[:,0]-tri[:,1]+tri[:,2]
o,q,s=chunks[23]
for i in range(q):
 row=struct.unpack_from('<H5h',raw,o+i*s);fourth[row[0]]=row[1:4]
points=np.concatenate([tri,fourth[:,None,:]],axis=1);points[flags&16==0,3,:]=tri[flags&16==0,2,:]
unit=words[9]/65536;references={};detailed=[]
(b/'references').mkdir(exist_ok=True)
for name in names:
 for i,r in enumerate(data[name]):
    camera=r['pose']['camera'];far=r['range_unreal'];key=(tuple(camera),far)
    if key not in references:
        result=subprocess.check_output([str(b/'reference'),*map(str,camera),str(far)],cwd=root);count=struct.unpack_from('<I',result)[0];ids=set(struct.unpack_from('<'+str(count)+'H',result,4));references[key]=ids
        (b/'references'/f'case-{i:02}.json').write_text(json.dumps(sorted(ids)))
    ref=references[key];submitted=set(r['world_ids']);eligible=submitted&ref
    yaw,pitch=[v*math.tau/32768 for v in camera[3:]];forward=np.array([math.sin(yaw)*math.cos(pitch),math.sin(pitch),-math.cos(yaw)*math.cos(pitch)])
    depths=((points-np.array(camera[:3]))@forward)/unit
    deepest=min(far,float(depths[list(eligible)].max())) if eligible else 0
    m=r['metrics'];summary=dict(variant=name,pose=r['pose']['name'],range_unreal=far,fps=r['fps'],fps_min_repeat=min(r['repetition_fps']),fps_max_repeat=max(r['repetition_fps']),ram_used_bytes=m['ram_used_bytes']['median'],ram_free_min_bytes=m['ram_free_bytes']['min'],texture_vram_bytes=m['texture_vram_bytes']['median'],palette_vram_bytes=m['palette_vram_bytes']['median'],world_coverage_percent=100*len(eligible)/len(ref) if ref else 100,reference_world_primitives=len(ref),eligible_admitted=len(eligible),eligible_omitted=len(ref-eligible),farthest_eligible_depth_unreal=deepest,submitted_polygons=m['submitted_polygons']['median'],submitted_vertices=m['submitted_vertices']['median'],model_polygons=m['prop_polygons']['median'],model_instances=m['prop_instances']['median'],model_polygons_saved=m['lod_saved']['median'],visibility_ms=m['visibility_ticks']['median']*1024/33513982*1000,submission_ms=m['submission_ticks']['median']*1024/33513982*1000,gpu_overflow=m['gpu_overflow']['max'],reference_boundary_extras=len(submitted-ref) if name in ['culling','both'] else None)
    assert m['submitted_vertices']['max']<=6065 and m['submitted_polygons']['max']<=2003
    assert not summary['gpu_overflow']
    if name in ['none','lod']:assert summary['model_instances']==0
    detailed.append(summary)
def aggregate(rows):
 return dict(fps_median=statistics.median(r['fps'] for r in rows),fps_min=min(r['fps'] for r in rows),fps_max=max(r['fps'] for r in rows),ram_used_mib=statistics.median(r['ram_used_bytes'] for r in rows)/(1024**2),ram_free_min_kib=min(r['ram_free_min_bytes'] for r in rows)/1024,world_coverage_mean=statistics.mean(r['world_coverage_percent'] for r in rows),world_coverage_min=min(r['world_coverage_percent'] for r in rows),model_polygons_median=statistics.median(r['model_polygons'] for r in rows),model_instances_median=statistics.median(r['model_instances'] for r in rows),model_polygons_saved_sum=sum(r['model_polygons_saved'] for r in rows),submitted_polygons_median=statistics.median(r['submitted_polygons'] for r in rows),submitted_vertices_median=statistics.median(r['submitted_vertices'] for r in rows),visibility_ms_median=statistics.median(r['visibility_ms'] for r in rows),submission_ms_median=statistics.median(r['submission_ms'] for r in rows))
table={n:{str(far):aggregate([r for r in detailed if r['variant']==n and r['range_unreal']==far]) for far in [600,1200,2400]} for n in names}
result=dict(table=table,manifests=manifests,cases=detailed,method='12 fixed Vortex poses × 3 far planes × 4 independent builds; three moving-camera measurement windows per case. Completed submission counts over emulated time, not HUD or host FPS.',coverage_definition='Fraction of uncapped conservative visible-world candidates admitted to the capped submission. A geometry-budget proxy, not pixel visibility; native/reference fixed-point boundary differences are possible.',ram_scope='Resident ARM9 renderer RAM in an identical initial paused Vortex state. Not peak gameplay RAM after growing sound caches.',production='Culling enabled, original model geometry, opaque floors; benchmark LOD banks are not production assets.')
(b/'comparison.json').write_text(json.dumps(result,indent=2)+'\n')
with (b/'comparison.csv').open('w',newline='') as f:
 writer=csv.DictWriter(f,fieldnames=list(detailed[0]));writer.writeheader();writer.writerows(detailed)

colors=['#64748b','#d89219','#2975bd','#22845b'];fig,axes=plt.subplots(1,3,figsize=(14,4.4))
for n,color in zip(names,colors):
 x=[600,1200,2400];axes[0].plot(x,[table[n][str(v)]['fps_median'] for v in x],marker='o',label=labels[n],color=color,linestyle='--' if n=='lod' else '-')
 axes[2].plot(x,[table[n][str(v)]['world_coverage_mean'] for v in x],marker='o',label=labels[n],color=color,linestyle='--' if n=='lod' else '-')
axes[0].axhline(30,color='#a3a3a3',linestyle=':',label='30 FPS goal');axes[0].set(title='Moving-camera render rate',xlabel='Far plane (Unreal units)',ylabel='Median rendered FPS',ylim=(0,33))
axes[1].bar([labels[n] for n in names],[table[n]['1200']['ram_used_mib'] for n in names],color=colors);axes[1].set(title='Resident RAM at 1,200 units',ylabel='ARM9 RAM used (MiB)',ylim=(0,4));axes[1].tick_params(axis='x',labelrotation=20)
axes[2].set(title='World geometry admitted',xlabel='Far plane (Unreal units)',ylabel='Mean candidate coverage (%)',ylim=(0,105))
for ax in [axes[0],axes[2]]:ax.set_xticks([600,1200,2400]);ax.grid(alpha=.22)
fig.suptitle('Unreal DS: LOD / culling ablation — opaque floors, 16×16 assets, original-detail weapons')
handles,legend_labels=axes[0].get_legend_handles_labels();fig.legend(handles,legend_labels,loc='lower center',ncol=5,bbox_to_anchor=(.5,-.01));fig.tight_layout(rect=(0,.08,1,.93));fig.savefig('/workspace/unreal-ds-render-matrix.png',dpi=150);plt.close(fig)

font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',12);small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',11)
selected=['Armoury','Execution room','Steam duct','Rear machinery','Cargo lower','Emergency exit'];frames=[]
for pose in selected:
 im=Image.new('RGB',(1024,460),'#151a22');draw=ImageDraw.Draw(im);draw.text((8,5),f'{pose} — range 1,200 Unreal units — matched paused images; motion-measured FPS shown',font=font,fill='white')
 for j,name in enumerate(names):
    i=next(i for i,r in enumerate(data[name]) if r['pose']['name']==pose and r['range_unreal']==1200);pi=i//3;r=next(r for r in detailed if r['variant']==name and r['pose']==pose and r['range_unreal']==1200);x=(j%2)*512;y=28+(j//2)*216
    draw.text((x+4,y),f"{labels[name]} | motion {r['fps']:.1f} FPS | free {r['ram_free_min_bytes']/1024:.0f} KiB | coverage {r['world_coverage_percent']:.1f}%",font=small,fill=colors[j]);im.paste(Image.open(b/name/f'pose-{pi:02}-1200.png'),(x,y+20))
 frames.append(im)
frames[0].save('/workspace/unreal-ds-render-matrix-views.png')
encoder=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1024x460','-r','15','-i','pipe:0','-an','-c:v','libx264','-preset','medium','-crf','25','-pix_fmt','yuv420p','-movflags','+faststart','/workspace/unreal-ds-render-matrix-comparison.mp4'],stdin=subprocess.PIPE)
for im in frames:
 for _ in range(45):encoder.stdin.write(im.tobytes())
encoder.stdin.close();assert encoder.wait()==0
print(json.dumps(table,indent=2))
