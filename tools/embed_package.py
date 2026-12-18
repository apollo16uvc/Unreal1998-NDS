"""Embed a local, version-61 package for on-device table inspection."""
import pathlib
import struct
import sys

data = pathlib.Path(sys.argv[1]).read_bytes()
if len(data) < 44 or struct.unpack_from('<II', data) != (0x9E2A83C1, 61):
    raise SystemExit('Expected an Unreal version-61 package')
if len(data) > 256 * 1024:
    raise SystemExit('Inspection ROM limits embedded packages to 256 KiB')
out = pathlib.Path('build/package_data.h')
out.parent.mkdir(exist_ok=True)
out.write_text('/* Generated from local data; do not commit. */\n'
               'static const unsigned char package_data[] = {\n' +
               '\n'.join(','.join(str(b) for b in data[i:i+24])+','
                         for i in range(0, len(data), 24)) + '\n};\n')
print(f'Embedded {len(data)} bytes. Rebuild the ROM; press A for package tables.')
