"""Rebuild generated DS assets from the user's local ISO and source checkout."""
import argparse
import json
import pathlib
import subprocess
import sys
import shutil

parser=argparse.ArgumentParser()
parser.add_argument('--iso',type=pathlib.Path,required=True)
parser.add_argument('--source',type=pathlib.Path,required=True)
parser.add_argument('--asset-root',type=pathlib.Path,required=True)
args=parser.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]
iso=args.iso.resolve();source=args.source.resolve();assets=args.asset_root.resolve()

def run(name,*arguments):
    subprocess.run([sys.executable,str(root/'tools'/name),*map(str,arguments)],cwd=root,check=True)

(root/'build/nitrofs/textures').mkdir(parents=True,exist_ok=True)
run('embed_package.py',source/'Engine/Maps/Entry.unr')
if not (assets/'maps/Vortex2.unr').exists() or not (assets/'packages/Starship.utx').exists():
    run('extract_iso.py',iso,assets)
run('export_campaign_audio.py',assets/'packages',assets/'maps/Vortex2.unr',assets/'maps/NyLeve.unr')
# NyLeve and the hit sprites were last baked with the first build's importer.
# Use its code on the original input data to reproduce the shipped pixels.
early=(root/'history/1/tools').resolve()
for map_name,folder in [('Vortex2','vortex'),('NyLeve','nyleve')]:
    destination=root/'build/campaign'/folder
    run(early/'export_bsp.py' if folder=='nyleve' else 'export_bsp.py',assets/'maps'/(map_name+'.unr'),assets/'packages','--out',destination)
    run('pack_world_quads.py',destination/(map_name+'.uds'))
    run('export_actor_catalog.py',assets/'maps'/(map_name+'.unr'),'--out',destination/'actors.json')
    nitro=root/'build/nitrofs/maps';nitro.mkdir(parents=True,exist_ok=True)
    run('pack_map_planes.py', destination/(map_name+'.uds'), nitro/(folder+'.uds'))
run('pack_map_animation.py')
# Preserve host integration/asset budget fixtures; these headers are not linked
# into the campaign ROM, which loads one map at a time from NitroFS.
for name in ['bsp_data.h','textures.h','bsp_report.json']:
    shutil.copyfile(root/'build/campaign/vortex'/name,root/'build'/name)
run('export_vortex_meshes.py',assets/'maps/Vortex2.unr',assets/'packages',source)
run('export_vortex_effects.py',assets/'packages')
run('export_vortex_debris.py',assets/'packages')
run('export_weapons.py',source,assets/'packages')
run('export_hud.py',source)
run(early/'export_dispersion.py',assets/'packages')
run('export_surface_detail.py',assets/'packages')
run('export_audio.py',assets/'packages',source,'--campaign')
manifest=dict(iso=str(iso),source=str(source),maps=['Vortex2.unr','NyLeve.unr'],
              texture_report='bsp_report.json',weapon_report='weapon_report.json',
              audio_report='audio_report.json')
(root/'build/asset_manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Assets ready. Run make docker, then make test.')
