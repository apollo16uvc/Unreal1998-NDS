"""Reuse a VFS SDK image read-only instead of cloning its whole filesystem.

Optional fallback for space-constrained rootless Docker environments. The normal
`make docker` build remains available. Only the project at /tmp is writable.
"""
import json,os,pathlib,re,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1]
if (root/'build/audio/vortex.s3m').is_file():
    from prepare_sfx import prepare
    from prepare_music import prepare_music
    prepare(root/'build')
    prepare_music(root/'build')
sdk=re.search(r'^SDK_IMAGE := (.+)$',(root/'Makefile').read_text(),re.M)[1]
data=json.loads(subprocess.check_output(['docker','image','inspect',sdk]))[0]
if data['GraphDriver']['Name']!='vfs':raise SystemExit('This fallback requires the VFS storage driver; use make docker.')
source=data['GraphDriver']['Data']['SourceDir']
busybox='busybox@sha256:a7dbc319b1438115a207e11930dc4bb3e643dcb3ec0bdd694bb36cd8fad289ec'
command=['docker','run','--rm','--read-only','-v',source+':/sdk:ro','-v',str(root)+':/sdk/tmp',busybox,'chroot','/sdk','/usr/bin/env',*data['Config']['Env'],'/usr/bin/setpriv',f'--reuid={os.getuid()}',f'--regid={os.getgid()}','--clear-groups','/usr/bin/make','--directory=/tmp',*(sys.argv[1:] or ['all','symbols'])]
raise SystemExit(subprocess.call(command))
