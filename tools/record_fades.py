"""Record a controller-driven audio run, checking tracker volume on the ARM7."""
import json
from pathlib import Path
import re
import struct
import subprocess

from libretro_session import Session
from music_probe import MusicProbe
import vortex_walkthrough as route


class AudioSession(Session):
    def video(self, *args):
        pass


def run():
    args = route.args
    controller = route.Controller()
    session = AudioSession(args.core, args.rom, controller.input)
    probe = MusicProbe(session, route.symbols)
    # Pinned Maxmod mpl_layer_information, ARM7 offsets from player_types.h.
    layout = Path('build/diagnostic-arm7.map').read_text()
    layer = int(re.search(r'(0x[0-9a-f]+)\s+mmLayerMain\b', layout)[1], 16) - 0x03800000
    rate = int(session.av.timing.sample_rate)
    fps = session.av.timing.fps
    exit_frame = None
    samples = []
    previous = None
    errors = [0, 0, 0]
    try:
        for i in range(round(fps*args.seconds)):
            row = controller.update(session)
            if controller.failure:
                raise RuntimeError(controller.failure)
            if controller.complete and exit_frame is None:
                exit_frame = i
            if row:
                if not row['map']:
                    for n,key in enumerate(('audio_load_errors','audio_handle_rejects','dropped_sounds')):
                        errors[n] = max(errors[n], row[key])
                gain, step, target, tick = session.read(route.symbols['music_fade'], '4I')
                state = (row['map'], step, target)
                if state != previous or i % (6 if step else 60) == 0:
                    voices = probe.capture()
                    offset = probe.start + layer
                    volume, = struct.unpack_from('<H',probe.state,offset+56)
                    event = dict(t=round(len(session.pcm)/(4*rate),4), map=row['map'],
                                 level=gain, step=step, target=target, arm7=volume,
                                 active=probe.state[offset+8][0], order=probe.state[offset+2][0],
                                 voices=voices['playing'])
                    samples.append(event)
                    if state != previous:
                        print('MUSIC',event,flush=True)
                    previous = state
            session.step()
            if exit_frame is not None and i-exit_frame >= fps*8:
                break
    finally:
        session.close()
    if not controller.complete or len(controller.room_visits)!=len(route.rooms):
        raise RuntimeError('Incomplete run')
    result = dict(rom=route.rom_hash, seconds=len(session.pcm)/(4*rate), rooms=controller.room_visits,
                  failures=dict(zip(('load','handle','queue'),errors)), samples=samples)
    (args.out/'fades.json').write_text(json.dumps(result,indent=1)+'\n')
    subprocess.run(['ffmpeg','-loglevel','error','-y','-f','s16le','-ar',str(rate),'-ac','2',
                    '-i','pipe:0','-c:a','aac','-b:a','128k','-movflags','+faststart',
                    str(args.out/'run.m4a')], input=session.pcm,check=True)
    print('Completed',result['seconds'],result['failures'],flush=True)


if __name__ == '__main__':
    run()
