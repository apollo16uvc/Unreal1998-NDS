"""Input-only DS walkthrough with read-only RAM feedback. No debug map switch.

The native route planner supplies geometric waypoints. Completion requires the
running ROM to travel to NyLeve through its real exit. No memory writes, game
state restoration, event injection or inventory changes are used.
"""
import argparse
import gzip
import hashlib
import json
import math
import pathlib
import struct
import subprocess
import time
import wave
from libretro_session import Session

parser=argparse.ArgumentParser()
parser.add_argument('--music-probe',action='store_true',help='Track music voices in the DeSmuME ARM7 mixer')
parser.add_argument('--telemetry-gzip',action='store_true',help='Compress full-rate telemetry and remove the temporary silent video')
parser.add_argument('--fast-route',action='store_true')
parser.add_argument('--rooms',help='Required physical room checkpoints')
parser.add_argument('--compact-video',action='store_true')
parser.add_argument('--out',required=True,type=pathlib.Path)
parser.add_argument('--rom',default='unreal-ds.nds')
parser.add_argument('--core',default='tooling/desmume_libretro.so')
parser.add_argument('--symbols',default='build/symbols.txt')
parser.add_argument('--seconds',type=int,default=600)
parser.add_argument('--route',default='build/vortex-route.csv')
parser.add_argument('--survey',help='Area manifest for controller-driven 360 degree inspections')
args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
rom_hash=hashlib.sha256(pathlib.Path(args.rom).read_bytes()).hexdigest()
symbols={p[3]:int(p[0],16) for line in pathlib.Path(args.symbols).read_text().splitlines() if len(p:=line.split())==4}
symbols.update({k.split('.')[0]:v for k,v in list(symbols.items()) if '.' in k})
raw=pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes();header=struct.unpack_from('<32I',raw)
chunks={}
for n in range(header[3]):
 kind,offset,count,stride=struct.unpack_from('<4I',raw,128+n*16);chunks[kind]=(offset,count,stride)
offset,count,stride=chunks[12];actors=[struct.unpack_from('<4H3h3H16i',raw,offset+i*stride) for i in range(count)]
offset,count,stride=chunks[14];movers=[struct.unpack_from('<8H',raw,offset+i*stride) for i in range(count)]
cargo_mover=next(i for i,m in enumerate(movers) if actors[m[0]][9]==5259)
unit=header[9]/65536
points=[list(map(int,line.split(','))) for line in pathlib.Path(args.route).read_text().splitlines()]
areas=json.loads(pathlib.Path(args.survey).read_text()) if args.survey else []
rooms=json.loads(pathlib.Path(args.rooms).read_text()) if args.rooms else []
(args.out/'route.csv').write_text(pathlib.Path(args.route).read_text())
(args.out/'required-rooms.json').write_text(json.dumps(rooms,indent=2)+'\n')
cargo_wait=next((i for i,p in enumerate(points) if p==[3124,-2798,1364,2,2]),len(points)+10)
# The translator can be collected from the lift edge. Walk onto the landing
# before turning towards the gallery; the pickup radius extends over the shaft.
translator_landing=next((i for i,p in enumerate(points) if p[:3]==[-8052,-3828,352]),-1)
execution_lift=next(i for i,m in enumerate(movers) if actors[m[0]][9]==6688)
execution_descent=next((i for i,p in enumerate(points) if p==[-4048,-5682,100,2,2]),-100)
execution_board=next((i for i,p in enumerate(points) if p==[-4048,-5682,352,1,1]),-100)

class Controller:
 def __init__(self):
  self.keys=set();self.pointer=None;self.at=0;self.stuck_since=0;self.previous_at=-1
  self.execution_retry=-100;self.cargo_retry=-100;self.jump_until=0;self.last_jump=-1;self.touch_frame=-100;self.touch_rearm=0
  self.complete=False;self.failure='';self.events=[];self.last_report=-100;self.last_tick=-1
  self.translator_opened=None;self.translator_message=None;self.translator_x_until=0;self.translator_x_sent=False
  self.room_visits=[];self.room_steady_since=None;self.room_steady_name=None
  self.inspected=set();self.inspect_until=0;self.inspect_area=None
 def input(self,t,port,device,index,button):
  if port:return 0
  if device==1:return int(button in self.keys)
  if device==6 and self.pointer:
   x,y=self.pointer
   if button==2:return 1
   if button==0:return int((x+.5)/256*65536-32768)
   if button==1:return int((192+y+.5)/384*65536-32768)
  return 0
 def aim(self,pitch,goal,frame,yaw_error=0):
  error=goal-pitch
  if abs(error)<80 and abs(yaw_error)<80:
   self.pointer=None;self.touch_rearm=frame+3;return
  if frame<self.touch_rearm:return
  if self.pointer is None:
   self.pointer=(128,80) if args.fast_route else (96,70);self.touch_frame=frame;return
  if frame-self.touch_frame<3:return
  x,y=self.pointer;change=max(-8,min(8,round(-error/31.291)))
  horizontal=max(-14,min(14,round(-yaw_error/41.722))) if args.fast_route else 0
  if not 20<=y+change<=160 or not 20<=x+horizontal<=230:
   self.pointer=None;self.touch_rearm=frame+3;return
  self.pointer=(x+horizontal,y+change);self.touch_frame=frame
 def update(self,session):
  frame=session.frame;t=frame/session.av.timing.fps
  self.keys=set()
  if frame<90:return None
  p=session.read(symbols['campaign_player'],'11i');camera=session.read(symbols['retail_camera'],'6i')
  if not p[6]:return None
  if session.read(symbols['current_map'],'i')[0]==1:
   self.complete=True;self.pointer=None;return dict(t=t,map=1,waypoint=self.at,health=p[8],camera=camera)
  c=symbols['campaign'];states=session.read(c+4,'I')[0]
  if not 0x02000000<=states<0x02400000:return None
  ticks=session.read(c+2060,'I')[0];shake=session.read(c+3408,'i')[0]
  has_translator,show_translator,message=session.read(c+2072,'3i')
  translator_visible=bool(has_translator and show_translator)
  if not translator_visible:
   self.translator_opened=None;self.translator_message=None;self.translator_x_until=0
  elif self.translator_opened is None or message!=self.translator_message:
   self.translator_opened=t;self.translator_message=message;self.translator_x_sent=False
  if translator_visible and not self.translator_x_sent and t-self.translator_opened>=5:
   self.translator_x_until=t+.18;self.translator_x_sent=True
  if translator_visible and t<self.translator_x_until:self.keys.add(9) # DS X closes the translator.

  ms=session.read(c+2224,'I')[0]
  used=lambda actor:session.read(states+44*actor+4,'I')[0]
  b=session.read(symbols['combat'],'23i')
  x,y,z=[value/65536 for value in p[:3]];speed=math.hypot(p[3],p[5])/65536
  # Re-board through normal inputs if the short timed platform carried us back
  # upstairs before we cleared it. Never navigate lower-deck goals from above.
  if execution_descent<self.at<=execution_descent+5 and y>points[self.at][1]+90*unit and t-self.execution_retry>5:
   self.at=execution_descent-1;self.execution_retry=t;self.stuck_since=t
  if cargo_wait<self.at<=cargo_wait+3 and p[7] and y<points[self.at][1]-100*unit and t-self.cargo_retry>3:
   self.at=cargo_wait-4;self.cargo_retry=t;self.stuck_since=t
  if self.at==execution_descent-1 and p[7] and y<points[execution_descent][1]+60*unit:self.at=execution_descent+4;self.stuck_since=t
  for _ in range(20):
   if self.at>=len(points):break
   end=self.at
   while end<len(points) and points[end][3]<10000 and points[end][3]!=3:end+=1
   if not args.survey and end!=translator_landing and end<len(points) and points[end][3]>=30000 and used(points[end][3]%10000):self.at=end+1;continue
   goal=points[self.at];dx,dz=goal[0]-x,goal[2]-z;dy=goal[1]-y;distance=math.hypot(dx,dz)
   semantic=goal[3]
   if semantic==3 and not any(v['waypoint']==self.at for v in self.room_visits):break
   if semantic>=30000 and used(semantic%10000):
    if self.at!=translator_landing or (p[7] and abs(dy)<10*unit and distance<12*unit and speed<unit):
     self.at+=1;continue
   if 10000<=semantic<30000:
    actor=semantic%10000
    active=any(session.read(ms+100*i+64,'I')[0] or session.read(ms+100*i+48,'I')[0] for i,m in enumerate(movers) if m[0]==actor)
    if active:self.at+=1;continue
   # Pre-align and start leaving the timed execution lift near its lower stop.
   # Waiting to turn after arrival can miss its short authored bottom window.
   if self.at==execution_descent and p[7] and abs(y-goal[1])<30*unit:
    self.at+=4;continue
   if self.at==execution_board-1:
    key,_,_,_,moving=session.read(ms+100*execution_lift+48,'5I')
    if key!=1 or moving:break
   if self.at==execution_board:
    if p[7] and y>=goal[1]-3*unit and distance<20*unit and speed<unit:
     self.at+=1;continue
    break
   # A moving lift carries the player away from the planned boarding point.
   # Advance on actual grounding above its lower floor, then wait for the ride.
   if self.at==cargo_wait-2:
    key,_,_,_,moving=session.read(ms+100*cargo_mover+48,'5I')
    if key!=2 or moving:break # Wait outside the descending platform footprint.
   if self.at==cargo_wait-1:
    if p[7] and y>=goal[1]-3*unit and distance<20*unit and speed<unit:
     self.at+=1;continue
    break # Never advance from the floor underneath the platform or in mid-jump.
   if self.at==cargo_wait and p[7] and abs(dy)<30*unit and distance<160*unit:
    key=session.read(ms+100*cargo_mover+48,'I')[0]
    moving=session.read(ms+100*cargo_mover+64,'I')[0]
    if key==0 and not moving:self.at+=1;continue
   if semantic==2 and self.at!=cargo_wait and p[7] and abs(dy)<3*unit and distance<160*unit:
    self.at+=1;continue
   if args.fast_route and semantic==0 and distance<10*unit and p[7] and speed<unit and self.at+1<len(points) and abs(points[self.at+1][1]-y)<27*unit:
    self.at+=1;continue # Planner floor sample differs from the real moving/supporting surface.
   if args.fast_route and semantic==0 and not goal[4] and 0<self.at<len(points)-1 and points[self.at+1][3]==0 and not points[self.at+1][4]:
    previous=points[self.at-1];following=points[self.at+1]
    ax,az=goal[0]-previous[0],goal[2]-previous[2];bx,bz=following[0]-goal[0],following[2]-goal[2]
    lengths=math.hypot(ax,az)*math.hypot(bx,bz)
    if lengths and ax*bx+az*bz>.98*lengths and distance<60*unit+speed*3 and abs(dy)<15*unit:
     self.at+=1;continue
   if semantic<10000 and distance<10*unit and speed<unit and abs(dy)<(3 if semantic==2 else 27)*unit:
    self.at+=1;continue
   if args.survey and semantic>=30000 and distance<10*unit and speed<unit and abs(dy)<27*unit:
    self.at+=1;continue # Full health can leave an otherwise reachable pickup unconsumed.
   if semantic==0 and dy< -80*unit and distance<15*unit and self.at+1<len(points) and points[self.at+1][1]<y-40*unit:
    self.at+=1;continue # Descending route: proceed off the ledge toward the next lower-floor point.
   break
  if self.at>=len(points):self.failure='Waypoints exhausted before real map travel';return None
  goal=points[self.at];semantic=goal[3]
  dx,dz=goal[0]-x,goal[2]-z;dy=goal[1]-y;distance=math.hypot(dx,dz)
  yaw=int(math.atan2(dx,-dz)*5215.189175)&32767;error=(yaw-camera[3]+16384)%32768-16384
  if self.at==execution_descent and self.at+4<len(points):
   next_goal=points[self.at+4]
   yaw=int(math.atan2(next_goal[0]-x,-(next_goal[2]-z))*5215.189175)&32767
   error=(yaw-camera[3]+16384)%32768-16384
  cargo_approach=cargo_wait-3<=self.at<cargo_wait
  speed_limit=300 if cargo_approach else (340 if args.fast_route else 160)
  forward=abs(error)<1200 and distance>speed*(8 if cargo_approach else (7 if args.fast_route else 10))+4*unit and speed<speed_limit*unit/60
  stuck=t-self.stuck_since if self.at==self.previous_at else 0
  jump=p[7] and ((goal[4]==1 and dy>15*unit and 15*unit<distance<60*unit) or (stuck>1.5 and 15*unit<dy<65*unit))
  # Returning from the execution room crosses a raised sill. The camera can
  # reach the next waypoint's plane before the player's feet clear the lip.
  if tuple(goal[:3])==(-3300,-5682,748) and z>1900 and y< -5650 and stuck>1 and p[7]:
   jump=True
  # Jump from the cargo lift onto the raised exit sill before losing support.
  if self.at==cargo_wait+2 and p[7] and 8*unit<dy<65*unit and 12*unit<distance<55*unit and abs(error)<800 and forward:jump=True
  if cargo_approach and p[7] and 15*unit<dy<60*unit and distance<60*unit:jump=True
  if self.at==execution_board and p[7] and 15*unit<dy<65*unit and distance<60*unit:jump=True
  # Jump the execution lift's raised sill when the short lower-deck path
  # meets its conservative collision hull; this is ordinary B-button input.
  if execution_descent<self.at<=execution_descent+5 and p[7] and 3*unit<dy<65*unit and distance<160*unit:jump=True
  if shake and semantic!=2:forward=False;jump=False;self.stuck_since=t
  if semantic==2:forward=False;jump=False
  if 10000<=semantic<20000 and distance<40*unit and actors[semantic%10000][5]-y>40*unit and p[7]:jump=True
  pitch_goal=0;fire=False
  if 20000<=semantic<30000 and distance<250*unit and b[22]&1:
   target=actors[semantic%10000][4:7];fx,fz=target[0]-camera[0],target[2]-camera[2]
   yaw=int(math.atan2(fx,-fz)*5215.189175)&32767;error=(yaw-camera[3]+16384)%32768-16384
   pitch_goal=int(math.atan2(target[1]-camera[1],math.hypot(fx,fz))*5215.189175)
   if 'weapon_streams' in symbols or 'disp_stream' in symbols:
    # Aim from the retail muzzle offset rather than the prototype camera origin.
    for _ in range(4):
     ya=yaw/5215.189175;pa=pitch_goal/5215.189175;sy,cy,sp,cp=math.sin(ya),math.cos(ya),math.sin(pa),math.cos(pa)
     f=(sy*cp,sp,-cy*cp);r=(-cy,0,-sy);u=(-sy*sp,cp,cy*sp)
     origin=[camera[j]+unit*(15.8*f[j]+10*r[j]-17*u[j]) for j in range(3)]
     delta=[target[j]-origin[j] for j in range(3)]
     yaw=int(math.atan2(delta[0],-delta[2])*5215.189175)&32767
     pitch_goal=int(math.atan2(delta[1],math.hypot(delta[0],delta[2]))*5215.189175)
    error=(yaw-camera[3]+16384)%32768-16384
   forward=False;fire=abs(error)<300 and abs(pitch_goal-camera[4])<200
  turn_threshold=2000 if args.fast_route else 90
  if error>turn_threshold:self.keys.add(1)
  if error< -turn_threshold:self.keys.add(8)
  if forward:self.keys.add(4)
  if fire:self.keys.add(10)
  if jump and t-self.last_jump>.4:self.last_jump=t;self.jump_until=t+.12
  if t<self.jump_until:self.keys.add(0)
  room=next((room for room in rooms if room['waypoint']==self.at and not any(v['waypoint']==self.at for v in self.room_visits)),None)
  if room and distance<12*unit and abs(dy)<30*unit and p[7] and speed<unit:
   self.keys &= {9}
   delta=[room['look_at'][j]-camera[j] for j in range(3)]
   look_yaw=int(math.atan2(delta[0],-delta[2])*5215.189175)&32767
   error=(look_yaw-camera[3]+16384)%32768-16384
   pitch_goal=int(math.atan2(delta[1],math.hypot(delta[0],delta[2]))*5215.189175)
   if error>turn_threshold:self.keys.add(1)
   if error< -turn_threshold:self.keys.add(8)
   if abs(error)<150 and abs(pitch_goal-camera[4])<150:
    if self.room_steady_name!=room['name'] or self.room_steady_since is None:self.room_steady_name=room['name'];self.room_steady_since=t
    if t-self.room_steady_since>=room.get('hold_seconds',1.2):
     if p[9]<room.get('require_armour',0):self.failure='Armoury pickup not acquired'
     else:
      visit=dict(name=room['name'],waypoint=self.at,t=round(t,3),position=[round(x),round(y),round(z)],armour=p[9],camera=camera)
      if 'trigger_export' in room:
       trigger=next(i for i,a in enumerate(actors) if a[9]==room['trigger_export'])
       visit['trigger_state']=list(session.read(states+44*trigger,'4I'))
       if not visit['trigger_state'][1]:self.failure='Required room trigger not activated: '+room['name']
      self.room_visits.append(visit);print('ROOM VISIT '+json.dumps(visit),flush=True)
   else:self.room_steady_since=None
   self.stuck_since=t
  self.aim(camera[4],pitch_goal,frame,error if args.fast_route and abs(error)<=turn_threshold else 0)
  for area in areas:
   near=math.hypot(x-area['position'][0],z-area['position'][2])<100*unit and abs(y-area['position'][1])<60*unit
   if area['name'] not in self.inspected and area['waypoint']<=self.at<=area['waypoint']+3 and near and p[7] and speed<unit and t>=self.inspect_until:
    self.inspected.add(area['name']);self.inspect_until=t+3.4;self.inspect_area=area['name'];print('Inspecting '+area['name']+' at '+str(round(t,2)),flush=True);break
  if t<self.inspect_until:
   self.keys={8}|(self.keys & {9});self.pointer=None;self.stuck_since=t
  if self.at!=self.previous_at:
   row=dict(t=round(t,3),tick=ticks,waypoint=self.at,position=[round(x),round(y),round(z)],health=p[8],weapon=b[0],events=session.read(c+2064,'I')[0])
   print(json.dumps(row),flush=True);self.events.append(row);self.previous_at=self.at;self.stuck_since=t
  if p[8]<=0:self.failure='Player died'
  if stuck>65:self.failure='No progress for 65 seconds at waypoint '+str(self.at)
  row=dict(t=round(t,4),tick=ticks,map=0,waypoint=self.at,position=[round(x),round(y),round(z)],camera=camera,health=p[8],weapon=b[0],shots=b[8],keys=sorted(self.keys),pointer=self.pointer,translator_visible=translator_visible,translator_message=message,inspection=self.inspect_area if t<self.inspect_until else None)
  row.update(armour=p[9],room_visits=len(self.room_visits),grounded=p[7],velocity=list(p[3:6]),cargo=list(session.read(ms+100*cargo_mover,'22i')))
  for key in ('fog_zone','fog_density','reverb_zone','console_open','peak_polygons','peak_vertices','low_fps','min_free','fps','ram_used_bytes','ram_free_bytes','texture_vram_bytes','palette_vram_bytes','prop_omitted','mover_omitted','submitted_geometry','submitted_vertices','world_source_triangles','world_omitted_triangles','profile_physics','profile_visibility','profile_submission','render_epoch','prop_polygons','prop_occlusion_culled','prop_portal_culled','prop_lod_saved','lod_near','lod_medium','lod_far','mirror_active','mirror_triangles','mirror_pixels','mirror_ticks','total_scene_polygons','total_scene_vertices','total_scene_omissions','diagnostic_hw_polygons','diagnostic_hw_vertices','diagnostic_overflows','diagnostic_underflows','weapon_polygons','weapon_vertices','fx_polygons','fx_vertices','fx_omitted','debris_drawn','debris_omitted','mover_drawn','sound_cache_bytes','sound_cache_count','audio_requests','audio_started','audio_cache_rejects','audio_handle_rejects','audio_ambient_evictions','audio_landings','audio_pain','audio_deaths','audio_ambient_active','audio_ambient_rejects','audio_pending_count','audio_expired','audio_retries','audio_pinned_sample','audio_ambient_handoffs','audio_inaudible','audio_coalesced','audio_voice_preemptions','audio_load_errors'):
   if key in symbols:row[key]=session.read(symbols[key],'I')[0]
  if 'ram_free_bytes' in row and 'ram_used_bytes' not in row:
   row['ram_used_bytes']=4194304-row['ram_free_bytes']
  if 'actor_voices' in symbols and frame%6==0:
   voices=session.read(symbols['actor_voices'],'120I')
   row['ambient_handles']=[[voices[j],voices[j+2],voices[j+3]&65535] for j in range(0,120,5) if voices[j+3]&65535 and voices[j+4]]
  if 'arm7_diagnostics' in symbols:
   fields=('magic','sequence','wram_total','wram_unavailable','wram_free','static_bytes','heap_live','audio_channels','direct_voices','software_voices')
   row['arm7']=dict(zip(fields,session.read(symbols['arm7_diagnostics'],'10I')))
  row['dropped_sounds']=session.read(c+2620,'I')[0]
  row['world_omitted']=session.read(symbols['cached_stats']+4,'I')[0]
  if row['map']==0:
   sk=session.read(states+586*44,'11i')
   row['escape']=[sk[1],sk[2],*sk[8:11]]
   count=session.read(symbols['visible_prop_count'],'I')[0]
   row['props']=list(session.read(symbols['visible_props'],'60H')[:count])
  return row

if __name__ == '__main__':
 controller=Controller();session=Session(args.core,args.rom,controller.input)
 fps=session.av.timing.fps
 if args.music_probe:
  from music_probe import MusicProbe
  probe=MusicProbe(session,symbols)
 encoder_log=(args.out/'encoder.log').open('w')
 encoder=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','warning','-y','-f','rawvideo','-pixel_format','rgb24','-video_size','256x384','-framerate',str(fps),'-i','pipe:0','-vf','scale=256:384:flags=neighbor,fps=15,split=2[a][b];[a]crop=256:192:0:0[c];[b]crop=256:192:0:192[d];[c][d]hstack' if args.compact_video else 'scale=512:768:flags=neighbor','-c:v','libx264','-preset','fast' if args.compact_video else 'veryfast','-crf','27' if args.compact_video else '20','-pix_fmt','yuv420p',str(args.out/'silent.mp4')],stdin=subprocess.PIPE,stderr=encoder_log)
 started=time.monotonic();records=[];last_shot=-100;success_at=None
 try:
  for frame in range(math.ceil(args.seconds*fps)):
   row=controller.update(session)
   if row and args.music_probe and frame%60==0:
    row['music']=probe.capture()
   if row:records.append(row)
   session.step()
   if session.latest:encoder.stdin.write(session.latest.tobytes())
   if frame%int(10*fps)==0 and session.latest:session.latest.save(args.out/f'frame-{int(frame/fps):04}.png')
   if controller.complete:
    if success_at is None:success_at=frame;print('REAL EXIT: NyLeve loaded',flush=True)
    if frame-success_at>fps*4:break
   if controller.failure:
    print('FAILED:',controller.failure,flush=True);session.latest.save(args.out/'failure.png');break
 finally:
  encoder.stdin.close();status=encoder.wait();encoder_log.close()
  if not args.compact_video:
   with wave.open(str(args.out/'audio.wav'),'wb') as audio:
    audio.setnchannels(2);audio.setsampwidth(2);audio.setframerate(int(session.av.timing.sample_rate));audio.writeframes(session.pcm)
  session.close()
 if status:raise RuntimeError('Video encoding failed')
 audio_input=['-f','s16le','-ar',str(int(session.av.timing.sample_rate)),'-ac','2','-i','pipe:0'] if args.compact_video else ['-i',str(args.out/'audio.wav')]
 subprocess.run(['ffmpeg','-hide_banner','-loglevel','warning','-y','-i',str(args.out/'silent.mp4'),*audio_input,'-c:v','copy','-c:a','aac','-b:a','64k' if args.compact_video else '160k','-shortest','-movflags','+faststart',str(args.out/'video.mp4')],input=bytes(session.pcm) if args.compact_video else None,check=True)
 if args.telemetry_gzip:
  with gzip.open(args.out/'telemetry.json.gz','wt') as stream:json.dump(records,stream,separators=(',',':'))
  (args.out/'silent.mp4').unlink()
 else:(args.out/'telemetry.json').write_text(json.dumps(records,separators=(',',':')))
 (args.out/'checkpoints.json').write_text(json.dumps(controller.events,indent=2)+'\n')
 summary=dict(rooms=controller.room_visits,fast_route=args.fast_route,completed=controller.complete,failure=controller.failure,seconds=session.frame/fps,frames=session.frame,waypoint=controller.at,rom_sha256=rom_hash,wall_seconds=time.monotonic()-started,test_scope='Read-only RAM feedback; controller/touch inputs only; no debug map switch, memory writes, event injection, save states or inventory changes')
 (args.out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(summary,indent=2),flush=True)
 if controller.complete and len(controller.room_visits)!=len(rooms):raise RuntimeError('Required room coverage incomplete')
 if not controller.complete:raise SystemExit(4)
