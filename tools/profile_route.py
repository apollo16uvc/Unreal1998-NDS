"""Measure the input-driven Vortex route without encoding video or audio."""
import gzip
import json
from libretro_session import Session
import vortex_walkthrough as v


class Headless(Session):
    def video(self, *args):
        pass

    def batch(self, samples, count):
        return count


controller = v.Controller()
session = Headless(v.args.core, v.args.rom, controller.input)
rows = []
try:
    for frame in range(round(session.av.timing.fps * v.args.seconds)):
        row = controller.update(session)
        if controller.complete or controller.failure:
            break
        if row:
            rows.append(row)
        session.step()
finally:
    session.close()
with gzip.open(v.args.out / 'telemetry.json.gz', 'wt', compresslevel=5) as f:
    json.dump(rows, f, separators=(',', ':'))
elapsed = rows[-1]['t'] - rows[0]['t']
renders = rows[-1]['render_epoch']//2 - rows[0]['render_epoch']//2
summary = dict(rom=v.rom_hash, frames=len(rows), completed=controller.complete,
               failure=controller.failure, rooms=controller.room_visits,
               seconds=rows[-1]['t'], fps=renders / elapsed)
print(summary, flush=True)
(v.args.out / 'summary.json').write_text(json.dumps(summary, indent=2))
assert controller.complete and len(controller.room_visits) == len(v.rooms)
