"""Headless libretro/DeSmuME ROM smoke capture (requires Pillow).

Usage: python3 tools/emulator_smoke.py path/to/desmume_libretro.so
The emulator core is external tooling, not bundled project source.
"""
import ctypes as C
import pathlib
import sys
import wave
import struct
import array
from PIL import Image
from PIL import ImageChops

core = C.CDLL(str(pathlib.Path(sys.argv[1]).resolve()))
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
VIDEO = C.CFUNCTYPE(None, C.c_void_p, C.c_uint, C.c_uint, C.c_size_t)
AUDIO = C.CFUNCTYPE(None, C.c_int16, C.c_int16)
BATCH = C.CFUNCTYPE(C.c_size_t, C.c_void_p, C.c_size_t)
POLL = C.CFUNCTYPE(None)
INPUT = C.CFUNCTYPE(C.c_int16, C.c_uint, C.c_uint, C.c_uint, C.c_uint)


class Variable(C.Structure):
    _fields_ = [('key', C.c_char_p), ('value', C.c_char_p)]


class Game(C.Structure):
    _fields_ = [('path', C.c_char_p), ('data', C.c_void_p),
                ('size', C.c_size_t), ('meta', C.c_char_p)]


options = {}
pixel_format = 0
frame = 0
latest = None
pcm = bytearray()
directory = str(pathlib.Path('tooling').resolve()).encode()
LOG = C.CFUNCTYPE(None, C.c_int, C.c_char_p)


@LOG
def log_message(level, message):
    # The libretro logger is variadic; ignore its optional formatting args.
    pass


@ENV
def environment(command, data):
    global pixel_format
    if command == 27:
        C.cast(data, C.POINTER(C.c_void_p))[0] = C.cast(log_message, C.c_void_p).value
        return True
    if command in (9, 30, 31):
        C.cast(data, C.POINTER(C.c_char_p))[0] = directory
        return True
    if command == 10:
        pixel_format = C.cast(data, C.POINTER(C.c_int))[0]
        return pixel_format in (0, 1, 2)
    if command == 16:
        variables = C.cast(data, C.POINTER(Variable))
        i = 0
        while variables[i].key:
            value = variables[i].value.split(b'; ', 1)[-1].split(b'|')[0]
            options[variables[i].key] = value
            i += 1
        return True
    if command == 15:
        variable = C.cast(data, C.POINTER(Variable))[0]
        if variable.key not in options:
            return False
        variable.value = options[variable.key]
        return True
    if command == 17:
        C.cast(data, C.POINTER(C.c_bool))[0] = False
        return True
    if command in (11, 18):
        return True
    return False


@VIDEO
def video(data, width, height, pitch):
    global latest
    if not data or data == C.c_void_p(-1).value:
        return
    raw = C.string_at(data, pitch * height)
    if pixel_format == 1:
        latest = Image.frombytes('RGB', (width, height), raw, 'raw', 'BGRX', pitch)
    else:
        pixels = []
        for y in range(height):
            for x in range(width):
                n = int.from_bytes(raw[y*pitch+x*2:y*pitch+x*2+2], 'little')
                if pixel_format == 2:
                    pixels.append(((n>>11)*255//31, ((n>>5)&63)*255//63, (n&31)*255//31))
                else:
                    pixels.append((((n>>10)&31)*255//31, ((n>>5)&31)*255//31, (n&31)*255//31))
        latest = Image.new('RGB', (width, height))
        latest.putdata(pixels)


@AUDIO
def audio(left, right):
    pcm.extend(struct.pack('<hh',left,right))


@BATCH
def batch(data, count):
    if data:
        pcm.extend(C.string_at(data,count*4))
    return count


@POLL
def poll():
    pass


@INPUT
def input_state(port, device, index, button):
    return int(port == 0 and device == 1 and
               ((180 <= frame < 250 and button == 4)
                or (260 <= frame < 267 and button == 8)
                or (300 <= frame < 307 and button == 2)
                or (320 <= frame < 327 and button == 8)
                or (350 <= frame < 390 and button == 11)
                or (410 <= frame < 417 and button == 9) or (450 <= frame < 457 and button == 8)))


for name, callback in [('environment', environment), ('video_refresh', video),
                       ('audio_sample', audio), ('audio_sample_batch', batch),
                       ('input_poll', poll), ('input_state', input_state)]:
    fn = getattr(core, 'retro_set_'+name)
    fn.argtypes = [type(callback)]
    fn(callback)
core.retro_init()
core.retro_load_game.argtypes = [C.POINTER(Game)]
core.retro_load_game.restype = C.c_bool
game = Game(str(pathlib.Path('unreal-ds.nds').resolve()).encode(), None, 0, None)
if not core.retro_load_game(C.byref(game)):
    raise SystemExit('Emulator rejected ROM')
captures = {}
for frame in range(480):
    core.retro_run()
    if frame in (179, 259, 270, 330, 399, 439, 479):
        if latest is None:
            raise SystemExit('No emulator video output')
        name = {179: 'vortex2-firstperson', 259: 'vortex2-moved',
                270: 'dispersion-fired', 330: 'automag-fired',
                399: 'vortex2-turned', 439: 'chamber', 479: 'package'}[frame]
        latest.save('build/'+name+'.png')
        assert len(latest.getcolors(latest.width*latest.height) or []) > 4, 'Blank emulator output'
        captures[name] = latest.crop((0, 0, 256, 192)).copy()
        print('Captured', name, latest.size, flush=True)
assert ImageChops.difference(captures['vortex2-firstperson'], captures['vortex2-moved']).getbbox(), 'Movement did not change the 3D view'
assert ImageChops.difference(captures['vortex2-moved'], captures['vortex2-turned']).getbbox(), 'Turning did not change the 3D view'
assert ImageChops.difference(captures['chamber'], captures['vortex2-firstperson']).getbbox(), 'Retail view did not activate'
print('PASS: ROM boot, retail view toggle, movement, turning and package toggle', flush=True)
assert ImageChops.difference(captures['dispersion-fired'], captures['automag-fired']).getbbox(), 'Weapon switch/fire did not change the view'
samples = array.array('h',pcm)
if sys.byteorder != 'little':
    samples.byteswap()
assert samples and max(abs(v) for v in samples)>256, 'No audible emulator output'
with wave.open('build/audio-preview.wav','wb') as output:
    output.setnchannels(2)
    output.setsampwidth(2)
    output.setframerate(44100)
    output.writeframes(pcm)
print('PASS: weapon fire/switch and non-silent audio;',len(samples)//2,'stereo sample frames',flush=True)
core.retro_unload_game()
core.retro_deinit()
