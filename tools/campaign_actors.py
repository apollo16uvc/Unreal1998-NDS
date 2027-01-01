"""Pack original actor data for the native campaign systems. Unknown classes
remain in the complete typed JSON catalog; they are not silently simulated."""
import struct,json,pathlib
from export_bsp import properties,Reader

TYPES={'Teleporter':1,'Trigger':2,'TranslatorEvent':3,'Mover':4,'Dispatcher':5,'SpecialEvent':6,
       'Earthquake':7,'ExplosionChain':8,'MusicEvent':9,'DynamicAmbientSound':10,'AmbientSound':11,'BlockAll':12,'AlarmPoint':13,'ThingFactory':14,'BreakingGlass':15,'SmokeGenerator':16,'TriggerLight':17,'Spawnpoint':18,
       'Health':20,'Bandages':21,'SuperHealth':22,'Clip':23,'AutoMag':24,'DispersionPistol':25,
       'Armor':26,'KevlarSuit':27,'Translator':28,'NaliFruit':29,'WeaponPowerUp':30,'DeadChairMale':31,'BlockMonsters':32,
       'SkaarjWarrior':50,'LesserBrute':51,'Tentacle':52,'Manta':53,'Nali':54}

def pack_actors(package,vertex,units):
    strings=bytearray(b'\0');rows=[];counts={}
    catalog_path=pathlib.Path('build/actor_sounds.json')
    sounds={r['reference']:r['index'] for r in json.loads(catalog_path.read_text())} if catalog_path.exists() else {}
    def sound(props,key):
        ref=Reader(props[key]).index() if key in props else 0
        return sounds.get('.'.join(package.reference(ref)).lower(),0) if ref else 0
    def text(value):
        offset=len(strings);strings.extend(value.encode('utf8')+b'\0');return offset
    def name(props,key,default='None'):
        if key in props:return Reader(props[key]).index()
        return next((i for i,n in enumerate(package.names) if n.lower()==default.lower()),0)
    def integer(props,key,default=0):return struct.unpack('<i',props[key])[0] if key in props else default
    def number(props,key,default):return struct.unpack('<f',props[key])[0] if key in props else default
    def message(props,key):return props.get(key,b'').split(b'\0',1)[0].decode('latin1')
    # Vortex puts several copies of the same voiced death cue on the chair's
    # trigger tag. Bind that cue to its one-shot reaction, including touch.
    chair_tags=set()
    event_sounds={}
    for obj in package.exports:
        if obj['cls']>=0:continue
        cls=package.names[package.imports[-obj['cls']-1][3]]
        if cls not in ('DeadChairMale','SpecialEvent'):continue
        props=properties(obj,package.names);tag=name(props,'Tag',cls)
        if cls=='DeadChairMale':chair_tags.add(tag)
        elif package.names[name(props,'InitialState')]=='PlaySoundEffect':
            event_sounds.setdefault(tag,set()).add(sound(props,'Sound'))
    chair_cues={tag:next(iter(event_sounds[tag])) for tag in chair_tags if len(event_sounds.get(tag,()))==1}
    pistol_runner=None
    pistol_slot=0
    vortex=package.path.stem.lower()=='vortex2'
    for index,obj in enumerate(package.exports):
        if obj['cls']>=0:continue
        cls=package.names[package.imports[-obj['cls']-1][3]]
        if cls in {'Vectors','Model','BspSurfs','Verts','BspNodes','Polys','Brush','Camera','Level','TextBuffer'}:continue
        actor_type=TYPES.get(cls,0)
        p=properties(obj,package.names);data=[0]*16
        position=vertex(struct.unpack('<3f',p.get('Location',bytes(12))))
        radius=number(p,'CollisionRadius',40);height=number(p,'CollisionHeight',40)
        flags=2|int(bool(p.get('bTriggerOnceOnly',b'\0')[0]))
        if p.get('bEnabled',b'\1')==b'\0' or p.get('bInitiallyActive',b'\1')==b'\0':flags&=~2
        if p.get('bDifficulty1',b'\1')==b'\0':flags&=~2
        if p.get('bHidden')==bytes([1]):flags|=4
        if not actor_type:
            data[0]=text(cls)
            if cls in ('Flashlight','SearchLight','SCUBAGear','ToxinSuit'):
                data[1]=integer(p,'Charge',0)
        elif cls=='Teleporter':
            data[0]=text(message(p,'URL'));data[1]=text(package.names[name(p,'Tag',cls)])
            pitch,yaw,roll=struct.unpack('<3i',p.get('Rotation',bytes(12)))
            data[2]=(8192-yaw//2)&32767
        elif cls=='Trigger':
            data[0]=p.get('TriggerType',b'\0')[0]
            data[1]=round(number(p,'RepeatTriggerTime',0)*60)
            data[2]=round(number(p,'ReTriggerDelay',0)*60)
            data[3]={'OtherTriggerToggles':1,'OtherTriggerTurnsOn':2,'OtherTriggerTurnsOff':3}.get(package.names[name(p,'InitialState')],0)
            data[4]=round(number(p,'DamageThreshold',0))
        elif cls=='TranslatorEvent':
            data[0]=text(message(p,'Message'));data[1]=text(message(p,'Hint'));data[2]=text(message(p,'AltMessage'))
            data[3]=round(number(p,'ReTriggerDelay',0)*60);data[4]=int(bool(p.get('bTriggerOnly',b'\0')[0]))
        elif cls=='Dispatcher':
            for i in range(8):
                suffix='' if not i else f'[{i}]'
                data[i]=name(p,'OutEvents'+suffix)
                data[8+i]=round(number(p,'OutDelays'+suffix,0)*60)
        elif cls=='Mover':
            data[0]=round(number(p,'MoveTime',1)*60);data[1]=round(number(p,'StayOpenTime',4)*60)
            data[2]=name(p,'InitialState','BumpOpenTimed');data[3]=p.get('NumKeys',b'\2')[0]
            data[4]=int(bool(p.get('bDamageTriggered',b'\0')[0]));data[5]=round(number(p,'DamageThreshold',0))
            for k,key in enumerate(['OpeningSound','OpenedSound','ClosingSound','ClosedSound','MoveAmbientSound']):data[6+k]=sound(p,key)
            data[11]=name(p,'BumpEvent')
            data[12]=name(p,'PlayerBumpEvent')
        elif cls=='SpecialEvent':
            data[0]=text(message(p,'Message'));data[1]=integer(p,'Damage',0)
            data[2]={'DamageInstigator':1,'KillInstigator':2,'PlaySoundEffect':3,'PlayersPlaySoundEffect':4,'PlayAmbientSoundEffect':5,'PlayerPath':6}.get(package.names[name(p,'InitialState')],0)
            data[3]=sound(p,'Sound')
            data[5]=int(data[2]==3 and data[3]!=0 and data[3]==chair_cues.get(name(p,'Tag',cls)))
        elif cls=='Earthquake':
            data[0]=round(number(p,'magnitude',2000));data[1]=round(number(p,'duration',5)*60)
            data[2]=round(number(p,'Radius',300)*units);data[3]=p.get('bThrowPlayer',b'\1')[0]
        elif cls in ('ExplosionChain','BreakingGlass'):
            data[0]=round(number(p,'Damage',100)*256);data[1]=round(number(p,'Size',1)*256)
            data[2]=round(number(p,'DelayTime',.3)*60);data[3]=round(number(p,'MomentumTransfer',100000));data[4]=p.get('bOnlyTriggerable',b'\0')[0]
            data[11]=sounds.get('unreali.general.breakglass' if cls=='BreakingGlass' else 'unreali.general.explo1',0)
            if cls=='BreakingGlass':
                # ExplodingWall emits fragments and its Event; it has no HurtRadius.
                data[0]=0;data[2]=0
                data[5]=round(number(p,'Numparticles',16));data[6]=round(number(p,'ParticleSize',.75)*256)
                ref=Reader(p['GlassTexture']).index() if 'GlassTexture' in p else 0
                texture='.'.join(package.reference(ref)).lower() if ref else ''
                data[7]=3 if texture.endswith('vscreen1') else 2 if texture.endswith('vscreen3') else 1
                data[8]=int(bool(p.get('bTranslucentGlass',b'\0')[0]))
                data[9]=round(number(p,'ExplosionDimensions',90)*units);data[10]=round(number(p,'ExplosionSize',100)*units)
                if 'BreakingSound' in p:data[11]=sound(p,'BreakingSound')
                data[1]=sounds.get('unreali.general.glasstink1',0);data[3]=sounds.get('unreali.general.glasstink2',0)
        elif cls=='MusicEvent':
            data[0]=p.get('SongSection',b'\0')[0];data[1]=p.get('Transition',b'\3')[0]
            data[2]=p.get('bSilence',b'\0')[0];data[3]=p.get('bOnceOnly',b'\0')[0]
        elif cls=='DynamicAmbientSound':
            for i in range(6):data[i]=sound(p,'Sounds'+('' if not i else f'[{i}]'))
            data[6]=round(number(p,'minReCheckTime',5)*60);data[7]=round(number(p,'maxReCheckTime',10)*60)
            data[8]=round(number(p,'playProbability',.6)*65536);data[9]=p.get('bDontRepeat',b'\0')[0];data[10]=p.get('bInitiallyOn',b'\0')[0]
        elif cls=='DeadChairMale':
            data[0]=chair_cues.get(name(p,'Tag',cls),0)
            radius=number(p,'CollisionRadius',22);height=number(p,'CollisionHeight',22)
        elif cls=='BlockMonsters':
            radius=number(p,'CollisionRadius',22);height=number(p,'CollisionHeight',22)
        elif cls=='AlarmPoint':
            data[0]=name(p,'NextAlarm');data[1]=p.get('bDestroyAlarmTriggerer',b'\0')[0]
            data[2]=round(number(p,'pausetime',0)*60);data[3]=sound(p,'AlarmSound')
        elif cls=='TriggerLight':
            data[0]=p.get('bInitiallyOn',b'\0')[0];data[1]=round(number(p,'ChangeTime',0)*60)
            data[2]={'TriggerTurnsOff':2,'TriggerTurnsOn':1}.get(package.names[name(p,'InitialState')],0)
        elif cls=='SmokeGenerator':
            data[0]=round(number(p,'SmokeDelay',.15)*60);data[1]=round(number(p,'BasePuffSize',1.75)*256);data[2]=round(number(p,'SizeVariance',1)*256);data[3]=integer(p,'TotalNumPuffs',200);data[4]=round(number(p,'RisingVelocity',75)*units)
        elif cls=='ThingFactory':
            ref=Reader(p['prototype']).index() if 'prototype' in p else 0
            data[0]=int(bool(ref) and package.reference(ref)[-1].lower()=='pheart')
            data[1]=integer(p,'maxitems',1);data[2]=integer(p,'capacity',1000000);data[3]=round(number(p,'interval',1)*60)
            data[4]=int(bool(p.get('bCovert',b'\0')[0]));data[5]=int(bool(p.get('bFalling',b'\1')[0]));data[6]=p.get('timeDistribution',b'\0')[0]
            for k,sample_name in enumerate(['gibp1','gibp3','gibp4','gibp5','gibp6']):data[7+k]=sounds.get('unreali.gibs.'+sample_name,0)
        elif cls=='Spawnpoint':
            data[0]=(8192-struct.unpack('<3i',p.get('Rotation',bytes(12)))[1]//2)&32767
        elif cls in ('BlockAll','AmbientSound'):
            data[0]=p.get('bBlockPlayers',b'\1')[0] if cls=='BlockAll' else 0
        elif actor_type>=50:
            if cls=='SkaarjWarrior':radius=number(p,'CollisionRadius',35);height=number(p,'CollisionHeight',46)
            data[0]=integer(p,'Health',{'SkaarjWarrior':210,'LesserBrute':180,'Tentacle':100,'Manta':50,'Nali':40}.get(cls,100))
            data[1]=name(p,'Orders');data[2]=name(p,'OrderTag');data[3]=round(number(p,'SightRadius',2500)*units)
            data[4]=name(p,'AlarmTag');data[5]=round(number(p,'GroundSpeed',440 if cls=='SkaarjWarrior' else 320)*units)
            data[6]=(8192-struct.unpack('<3i',p.get('Rotation',bytes(12)))[1]//2)&32767
        else:
            defaults={'Health':20,'Bandages':5,'SuperHealth':100,'Clip':20,'AutoMag':20,'DispersionPistol':50,'Armor':100,'KevlarSuit':100,'NaliFruit':29}
            data[0]=integer(p,'HealingAmount',integer(p,'AmmoAmount',integer(p,'Charge',defaults.get(cls,0))))
            if cls in ('AutoMag','DispersionPistol'):data[0]=integer(p,'PickupAmmoCount',defaults[cls])
            data[1]=200 if cls=='SuperHealth' else 100
            radius=number(p,'CollisionRadius',{'Health':22,'Bandages':14,'SuperHealth':16,'AutoMag':25,'DispersionPistol':25,'KevlarSuit':20,'WeaponPowerUp':12}.get(cls,20))
            height=number(p,'CollisionHeight',{'Health':8,'Bandages':4,'SuperHealth':19.5,'AutoMag':10,'DispersionPistol':10,'Armor':11,'KevlarSuit':30}.get(cls,8))
        if cls!='Dispatcher':
            data[12]=sound(p,'AmbientSound');data[13]=p.get('SoundVolume',bytes([42 if cls=='DynamicAmbientSound' else 128]))[0]
            data[14]=p.get('SoundPitch',b'\100')[0];data[15]=round(p.get('SoundRadius',bytes([64]))[0]*25*units)
        r=max(1,min(65535,round(radius*units)));h=max(1,min(65535,round(height*units)))
        if vortex and cls=='DispersionPistol' and obj['name']=='DispersionPistol0':
            pistol_slot=len(rows)+1
        if vortex and cls=='SkaarjWarrior' and obj['name']=='SkaarjWarrior0':
            pistol_runner=data
        rows.append(((actor_type,flags,name(p,'Tag',cls),name(p,'Event'),*position,r,h,index+1),data))
        counts[cls]=counts.get(cls,0)+1
    if pistol_runner is not None:
        pistol_runner[7]=pistol_slot
    return b''.join(struct.pack('<4H3h3H16i',*head,*data) for head,data in rows),bytes(strings),counts
