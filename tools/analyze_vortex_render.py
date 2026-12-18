"""Check a repeated-input Vortex render capture against its broken baseline."""
import argparse
import json
import pathlib
import statistics

parser = argparse.ArgumentParser()
parser.add_argument('--before', type=pathlib.Path, required=True)
parser.add_argument('--after', type=pathlib.Path, required=True)
parser.add_argument('--out', type=pathlib.Path, required=True)
args = parser.parse_args()
before = json.loads((args.before/'telemetry.json').read_text())
after = json.loads((args.after/'telemetry.json').read_text())

def sample(rows, second):
    return min(rows, key=lambda row: abs(row['t']-second))

def vortex(rows):
    return [row for row in rows if row['map'] == 0 and 1 < row['t'] < 30]

def stats(rows):
    rows = vortex(rows)
    fps = [row['fps'] for row in rows if row['fps']]
    return dict(frames=len(rows), frames_with_world_omissions=sum(row['omitted'] > 0 for row in rows),
                maximum_world_omissions=max(row['omitted'] for row in rows),
                median_fps=statistics.median(fps), minimum_fps=min(fps))

left, right = stats(before), stats(after)
old, new = sample(before, 4), sample(after, 4)
completed = [row for row in after if row['render_epoch'] > 0 and not row['render_epoch'] % 2]
checks = dict(
    matching_four_second_camera=all(old[key] == new[key] for key in ('map', 'position', 'yaw', 'pitch')),
    restores_four_second_world=old['omitted'] > 0 and new['omitted'] == 0 and new['drawn'] > old['drawn'],
    fewer_frames_with_world_omissions=right['frames_with_world_omissions'] < left['frames_with_world_omissions'],
    geometry_budget=max(row['submitted_geometry'] for row in after) <= 1500,
    completed_submission_samples=len(completed)>500,
    geometry_accounting=all(row['submitted_geometry'] == row['drawn']+row['mover_polygons']+row['prop_polygons'] for row in completed),
)
report = dict(checks=checks, before=left, after=right,
              four_second_view=dict(before={k: old[k] for k in ('position', 'yaw', 'pitch', 'drawn', 'omitted')},
                                    after={k: new[k] for k in ('position', 'yaw', 'pitch', 'drawn', 'omitted', 'prop_polygons', 'prop_omitted')}),
              limitations=['Repeated inputs can produce slightly different later poses when frame timing changes.',
                           'The 4-second comparison uses identical camera coordinates and angles.',
                           'World budget omissions and prop omissions remain in other views.',
                           'This checks a development capture, not original visual fidelity or campaign completion.'])
args.out.write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))
if not all(checks.values()):
    raise SystemExit('Vortex visual regression check failed')
