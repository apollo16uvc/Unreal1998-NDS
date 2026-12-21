"""Extract the original Vortex module and selected original weapon/step WAVs."""
import json
import pathlib
import sys
from game_assets import Package

packages,source=pathlib.Path(sys.argv[1]),pathlib.Path(sys.argv[2])
out=pathlib.Path('build/audio')
out.mkdir(exist_ok=True)
music=Package(packages/'Vortex.umx')
extension,data=music.media(1)
if extension!='s3m' or data[44:48]!=b'SCRM':
    raise SystemExit('Expected original Vortex S3M module')
(out/'vortex.s3m').write_bytes(data)
if '--campaign' in sys.argv[3:]:
    dusk_path=next(p for p in packages.iterdir() if p.stem.lower()=='dusk')
    dusk=Package(dusk_path)
    dusk_extension,dusk_data=dusk.media(1)
    if dusk_extension!='s3m' or dusk_data[44:48]!=b'SCRM':
        raise SystemExit('Expected original Dusk S3M module')
    (out/'dusk.s3m').write_bytes(dusk_data)
files={
    'suit_pickup.wav':'Pickups/suit1.wav',
    'water_in.wav':'Generic/dsplash.wav',
    'water_out.wav':'Generic/wtrexit1.wav',
    'flare_burn.wav':'Pickups/flareL1.wav',
    'flare_end.wav':'flak/expl2.wav',
    'flare_start.wav':'Pickups/flareS1.wav',
    'monster_pain.wav':'Skaarj/injur5.wav',
    'monster_death.wav':'Skaarj/death1a.wav',
    'gib_land.wav':'Gibs/gibP1.wav',
    'disp_shot.wav':'Dispersion/dshot1.wav',
    'disp_charge.wav':'Dispersion/powerup3.wav',
    'disp_impact.wav':'Dispersion/dpexplo4.wav',
    'disp_select.wav':'Dispersion/dpickup2.wav',
    'disp_fly.wav':'Dispersion/dfly1.wav',
    'disp_power1.wav':'Dispersion/number1.wav',
    'disp_power2.wav':'Dispersion/number2.wav',
    'disp_power3.wav':'Dispersion/number3.wav',
    'disp_power4.wav':'Dispersion/number4.wav',
    'stone_step1.wav':'Male/metal01.wav',
    'stone_step2.wav':'Male/metal02.wav',
    'stone_step3.wav':'Male/metal03.wav',
    'player_jump.wav':'Female/jump1.wav',
    'player_land.wav':'Generic/land1.wav',
    'player_land_grunt.wav':'Female/lland1.wav',
    'player_pain1.wav':'Female/linjur2.wav',
    'player_pain2.wav':'Female/linjur3.wav',
    'player_pain3.wav':'Female/hinjur4.wav',
    'player_death.wav':'Female/death1d.wav',
    'mag_shot.wav':'Automag/shot.wav',
    'weapon_select.wav':'Automag/cocking.wav',
    'metal_step.wav':'Female/mtwalk1.wav',
    'health_pickup.wav':'Pickups/health2.wav',
    'weapon_pickup.wav':'Pickups/genwep1.wav',
    'armor_pickup.wav':'Pickups/armour2.wav',
    'translator_message.wav':'Pickups/transA3.wav',
    'inventory_pickup.wav':'Pickups/genpick3.wav',
}
sound_root=source/'Source/Unreal/Sounds'
sound_paths={str(p.relative_to(sound_root)).lower():p for p in sound_root.rglob('*') if p.is_file()}
report=[dict(name='Vortex Rikers',bytes=len(data),format='s3m')]
for target,relative in files.items():
    data=sound_paths[relative.lower()].read_bytes()
    if data[:4]!=b'RIFF' or data[8:12]!=b'WAVE':
        raise SystemExit('Expected original WAV: '+relative)
    (out/target).write_bytes(data)
    report.append(dict(name=relative,bytes=len(data),format='wav'))
pathlib.Path('build/audio_report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
