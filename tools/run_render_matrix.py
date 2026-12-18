"""Build/measure four renderer variants, then restore the production build."""
import hashlib,json,pathlib,shutil,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1];b=root/'build/render-matrix'
variants=[('none',0,0),('lod',0,1),('culling',1,0),('both',1,1)]
try:
 for name,culling,lod in variants:
    out=b/name;out.mkdir(exist_ok=True)
    bank=b/'lod-assets' if lod else b
    header=bank/'vortex_props.h' if lod else b/'production-vortex_props.h'
    report=bank/'vortex_mesh_report.json' if lod else b/'production-vortex_mesh_report.json'
    shutil.copyfile(header,root/'build/vortex_props.h');shutil.copyfile(report,root/'build/vortex_mesh_report.json')
    config=f'#define RENDER_BENCHMARK 1\n#define RENDER_CPU_CULL {culling}\n#define RENDER_MODEL_LOD {lod}\n'
    (root/'build/benchmark_config.h').write_text(config);(out/'config.h').write_text(config)
    print('BUILD '+name,flush=True)
    with (out/'build.log').open('w') as stream:subprocess.run([sys.executable,'tools/build_sdk_low_disk.py','BENCHMARK=1','all','symbols'],cwd=root,stdout=stream,stderr=stream,check=True)
    shutil.copyfile(root/'build/unreal-ds.elf',out/'unreal-ds.elf');shutil.copyfile(root/'build/symbols.txt',out/'symbols.txt')
    with (out/'capture.log').open('w') as stream:subprocess.run([sys.executable,'tools/render_matrix_capture.py','--variant',name,'--culling',str(culling),'--lod',str(lod),'--out',str(out)],cwd=root,stdout=stream,stderr=stream,check=True)
    manifest=json.loads((out/'manifest.json').read_text());print('DONE '+name+' '+str(manifest['cases'])+' cases; ROM '+manifest['rom_sha256'],flush=True)
finally:
 print('RESTORING production: culling on, original models, opaque floors',flush=True)
 for name in ['vortex_props.h','vortex_mesh_report.json']:shutil.copyfile(b/('production-'+name),root/'build'/name)
 for name in ['main.o','scene.o']:(root/'build'/name).unlink(missing_ok=True)
 with (b/'production-restore-build.log').open('w') as stream:subprocess.run([sys.executable,'tools/build_sdk_low_disk.py','all','symbols'],cwd=root,stdout=stream,stderr=stream,check=True)
 with (b/'production-restore-tests.log').open('w') as stream:subprocess.run(['make','test'],cwd=root,stdout=stream,stderr=stream,check=True)
 (b/'production-restored.json').write_text(json.dumps(dict(culling=True,lod=False,rom_sha256=hashlib.sha256((root/'unreal-ds.nds').read_bytes()).hexdigest()),indent=2)+'\n')
