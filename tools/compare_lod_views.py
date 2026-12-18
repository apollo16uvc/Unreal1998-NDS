"""Compare settled, identical-camera emulator captures; not an FPS benchmark."""
import argparse,json,pathlib,statistics,subprocess
from PIL import Image,ImageDraw
p=argparse.ArgumentParser();p.add_argument('--before',required=True,type=pathlib.Path);p.add_argument('--after',required=True,type=pathlib.Path);p.add_argument('--out',required=True,type=pathlib.Path);a=p.parse_args()
before=json.loads((a.before/'views.json').read_text());after=json.loads((a.after/'views.json').read_text());assert len(before)==len(after)
rows=[]
for x,y in zip(before,after):
 assert x['camera']==y['camera'] and x['name']==y['name']
 rows.append(dict(name=x['name'],before_polys=x['prop_polygons'],after_polys=y['prop_polygons'],hidden=y['prop_occlusion_culled'],portal_hidden=y['prop_portal_culled'],levels=[y['lod_near'],y['lod_medium'],y['lod_far']],before_submission=x['profile_submission'],after_submission=y['profile_submission'],world_equal=x['world']==y['world']))
total_before=sum(x['before_polys'] for x in rows);total_after=sum(x['after_polys'] for x in rows)
summary=dict(views=len(rows),before_polygons=total_before,after_polygons=total_after,polygon_reduction_percent=100*(1-total_after/total_before),before_submission_median=statistics.median(x['before_submission'] for x in rows),after_submission_median=statistics.median(x['after_submission'] for x in rows),max_hidden=max(x['hidden'] for x in rows),world_counts_match=all(x['world_equal'] for x in rows))
a.out.with_suffix('.json').write_text(json.dumps(dict(summary=summary,views=rows),indent=2)+'\n')
selected=[i for i,x in enumerate(rows) if x['name'] in ['Waypoint 4','Waypoint 40','Waypoint 48','Waypoint 72','Waypoint 88','Waypoint 96']]
sheet=Image.new('RGB',(1024,224*len(selected)))
encoder=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','1024x224','-r','15','-i','-','-an','-c:v','libx264','-preset','medium','-crf','22','-pix_fmt','yuv420p','-movflags','+faststart',str(a.out.with_suffix('.mp4'))],stdin=subprocess.PIPE)
for n,i in enumerate(selected):
 im=Image.new('RGB',(1024,224));draw=ImageDraw.Draw(im)
 for x,folder,title in [(0,a.before,'BEFORE: fixed reduced models'),(512,a.after,'AFTER: model LOD + visibility culling')]:
  src=Image.open(folder/f'view-{i:02}.png');im.paste(src.crop((0,0,256,192)),(x,16));im.paste(src.crop((0,192,256,384)),(x+256,16));draw.text((x+4,2),title,fill='white')
 row=rows[i];draw.text((4,210),f"{row['name']} | Model polygons {row['before_polys']} -> {row['after_polys']} | LOD near/mid/far {row['levels']} | Hidden {row['hidden']} | Paused matched views",fill='white')
 sheet.paste(im,(0,n*224))
 for _ in range(30):encoder.stdin.write(im.tobytes())
encoder.stdin.close();assert encoder.wait()==0;sheet.save(a.out.with_suffix('.png'));print(json.dumps(summary,indent=2))
