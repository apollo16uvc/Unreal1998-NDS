"""Sample the ARM7 mixer during a DeSmuME capture without changing playback."""
import ctypes as C
from pathlib import Path
import re
import struct


class MusicProbe:
    def __init__(self, session, symbols):
        self.session = session
        self.bank = symbols['mmSampleBank']
        linker = Path('build/diagnostic-arm7.map').read_text()
        self.mixer = int(re.search(r'(0x[0-9a-f]+)\s+mm_mix_channels\b', linker)[1], 16) - 0x03800000
        core = session.core
        core.retro_serialize_size.restype = C.c_size_t
        core.retro_serialize.argtypes = [C.c_void_p, C.c_size_t]
        core.retro_serialize.restype = C.c_bool
        self.size = core.retro_serialize_size()
        self.state = C.create_string_buffer(self.size)
        self.tag = b'M7ER' + struct.pack('<2I', 1, 65536)
        self.start = None

    def capture(self):
        if not self.session.core.retro_serialize(self.state, self.size):
            raise RuntimeError('Could not inspect ARM7 memory')
        if self.start is None:
            self.start = self.state.raw.index(self.tag) + len(self.tag)
        assert self.state[self.start-len(self.tag):self.start] == self.tag
        pointers = [struct.unpack_from('<I', self.state, self.start+self.mixer+16*i)[0] & 0xffffff
                    for i in range(32)]
        base, = self.session.read(self.bank, 'I')
        samples = self.session.read(base, '50I')
        ids = {(p & 0xffffff)+8: i for i, p in enumerate(samples) if p}
        return dict(loaded=len(ids), playing=[ids[p] for p in pointers if p in ids])
