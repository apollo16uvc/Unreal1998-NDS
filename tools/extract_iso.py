"""Extract maps and asset packages from a local ISO. Requires pycdlib."""
import json
import pathlib
import struct
import sys
import pycdlib

image, destination = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
destination.mkdir(parents=True, exist_ok=True)
iso = pycdlib.PyCdlib()
iso.open(str(image))
kind = 'joliet_path' if iso.has_joliet() else 'iso_path'
records = []
for folder, dirs, files in iso.walk(**{kind: '/'}):
    for name in files:
        name_without_version = name.split(';')[0]
        suffix=pathlib.Path(name_without_version).suffix.lower()
        if suffix not in ('.unr','.utx','.umx','.uax','.u'):
            continue
        folder_name='maps' if suffix=='.unr' else 'packages'
        out = destination/folder_name/pathlib.Path(name_without_version).name
        out.parent.mkdir(exist_ok=True)
        iso.get_file_from_iso(local_path=str(out), **{kind: folder.rstrip('/')+'/'+name})
        data = out.read_bytes()
        records.append(dict(name=out.name, bytes=len(data), version=struct.unpack_from('<I', data, 4)[0]))
iso.close()
(destination/'inventory.json').write_text(json.dumps(records, indent=2)+'\n')
print(f'Extracted {len(records)} map/asset packages into {destination}')
