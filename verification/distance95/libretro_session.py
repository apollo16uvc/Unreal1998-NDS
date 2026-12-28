"""Minimal deterministic libretro frontend used for DS recording and analysis."""
import ctypes as C
import pathlib
import struct
from PIL import Image

ENV=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p)
VIDEO=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t)
AUDIO=C.CFUNCTYPE(None,C.c_int16,C.c_int16)
BATCH=C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t)
POLL=C.CFUNCTYPE(None)
INPUT=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)
LOG=C.CFUNCTYPE(None,C.c_int,C.c_char_p)

class Variable(C.Structure):
    _fields_=[('key',C.c_char_p),('value',C.c_char_p)]
class Game(C.Structure):
    _fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
class Geometry(C.Structure):
    _fields_=[('width',C.c_uint),('height',C.c_uint),('max_width',C.c_uint),('max_height',C.c_uint),('aspect',C.c_float)]
class Timing(C.Structure):
    _fields_=[('fps',C.c_double),('sample_rate',C.c_double)]
class AVInfo(C.Structure):
    _fields_=[('geometry',Geometry),('timing',Timing)]


class Session:
    def __init__(self,core_path,rom,input_callback):
        self.core=C.CDLL(str(pathlib.Path(core_path).resolve()))
        self.input=input_callback
        self.frame=0
        self.latest=None
        self.pcm=bytearray()
        self.format=0
        self.options={}
        self.overrides={b'melonds_touch_mode':b'touch',b'melonds_homebrew_sdcard':b'disabled'}
        self.directory=str(pathlib.Path('tooling').resolve()).encode()
        self.callbacks=[ENV(self.environment),VIDEO(self.video),AUDIO(self.audio),
                        BATCH(self.batch),POLL(lambda:None),INPUT(self.input_state)]
        self.logger=LOG(lambda level,message:None)
        for name,callback in zip(['environment','video_refresh','audio_sample','audio_sample_batch','input_poll','input_state'],self.callbacks):
            method=getattr(self.core,'retro_set_'+name)
            method.argtypes=[type(callback)]
            method(callback)
        self.core.retro_init()
        self.core.retro_load_game.argtypes=[C.POINTER(Game)]
        self.core.retro_load_game.restype=C.c_bool
        self.data=C.create_string_buffer(pathlib.Path(rom).read_bytes());self.game=Game(str(pathlib.Path(rom).resolve()).encode(),C.addressof(self.data),len(self.data)-1,None)
        if not self.core.retro_load_game(C.byref(self.game)):
            raise RuntimeError('Emulator rejected ROM')
        self.av=AVInfo()
        self.core.retro_get_system_av_info.argtypes=[C.POINTER(AVInfo)]
        self.core.retro_get_system_av_info(C.byref(self.av))
        self.core.retro_get_memory_data.argtypes=[C.c_uint]
        self.core.retro_get_memory_data.restype=C.c_void_p
        self.core.retro_get_memory_size.argtypes=[C.c_uint]
        self.core.retro_get_memory_size.restype=C.c_size_t
        self.ram=self.core.retro_get_memory_data(2)
        self.ram_size=self.core.retro_get_memory_size(2)
        if not self.ram or self.ram_size<4*1024*1024:
            raise RuntimeError('Emulator did not expose DS RAM')

    def environment(self,command,data):
        if command==27:
            C.cast(data,C.POINTER(C.c_void_p))[0]=C.cast(self.logger,C.c_void_p).value
            return True
        if command in (9,30,31):
            C.cast(data,C.POINTER(C.c_char_p))[0]=self.directory
            return True
        if command==10:
            self.format=C.cast(data,C.POINTER(C.c_int))[0]
            return self.format in (0,1,2)
        if command==16:
            values=C.cast(data,C.POINTER(Variable));i=0
            while values[i].key:
                self.options[values[i].key]=values[i].value.split(b'; ',1)[-1].split(b'|')[0]
                i+=1
            return True
        if command==15:
            value=C.cast(data,C.POINTER(Variable))[0]
            if value.key not in self.options and value.key not in self.overrides:
                return False
            value.value=self.overrides.get(value.key,self.options.get(value.key))
            return True
        if command==17:
            C.cast(data,C.POINTER(C.c_bool))[0]=False
            return True
        return command in (11,18)

    def video(self,data,width,height,pitch):
        if not data or data==C.c_void_p(-1).value:
            return
        raw=C.string_at(data,pitch*height)
        if self.format==1:
            self.latest=Image.frombytes('RGB',(width,height),raw,'raw','BGRX',pitch)
        else:
            mode='BGR;16' if self.format==2 else 'BGR;15'
            self.latest=Image.frombytes('RGB',(width,height),raw,'raw',mode,pitch)

    def audio(self,left,right):
        self.pcm.extend(struct.pack('<hh',left,right))

    def batch(self,data,count):
        if data:self.pcm.extend(C.string_at(data,count*4))
        return count

    def input_state(self,port,device,index,button):
        return self.input(self.frame/self.av.timing.fps if hasattr(self,'av') else 0,port,device,index,button)

    def read(self,address,fmt):
        offset=address-0x02000000
        size=struct.calcsize('<'+fmt)
        if offset<0 or offset+size>self.ram_size:
            raise ValueError('RAM read outside emulated system memory')
        return struct.unpack('<'+fmt,C.string_at(self.ram+offset,size))

    def step(self):
        self.core.retro_run()
        self.frame+=1

    def close(self):
        self.core.retro_unload_game()
        self.core.retro_deinit()
