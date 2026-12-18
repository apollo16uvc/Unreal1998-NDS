"""Summarize paired moving-view probes and independent controller-driven runs."""
import argparse
import gzip
import json
from pathlib import Path
from statistics import mean

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('baseline', type=Path)
parser.add_argument('candidate', type=Path)
args = parser.parse_args()
ticks_per_ms = 33513982 / 1024 / 1000


def measure(directory):
    views = json.loads((directory / 'views.json').read_text())
    run = json.loads((directory / 'summary.json').read_text())
    with gzip.open(directory / 'telemetry.json.gz') as f:
        samples = json.load(f)
    # Odd epochs can mix two submissions. Even epochs can be sampled twice.
    complete = {r['render_epoch']: r for r in samples if r['render_epoch'] % 2 == 0}
    assert run['completed'] and not run['failure']
    assert {'Execution room', 'Armoury'} <= {r['name'] for r in run['rooms']}
    stats = dict(views=len(views), observed_even_epochs=len(complete),
                 route_fps=run['fps'], seconds=run['seconds'])
    for k in ('visibility', 'submission'):
        stats[k+'_ms'] = mean(v[k] for v in views) / ticks_per_ms
    costs = sorted(v['visibility'] + v['submission'] for v in views)
    stats['combined_ms'] = mean(costs) / ticks_per_ms
    stats['p95_ms'] = costs[(len(costs)*95-1)//100] / ticks_per_ms
    for k in ('world', 'source', 'lost', 'movers', 'models', 'props', 'skipped'):
        stats['mean_'+k] = mean(v[k] for v in views)
    stats['min_free_KiB'] = min(r['ram_free_bytes'] for r in samples) / 1024
    for k in ('total_scene_polygons', 'total_scene_vertices', 'diagnostic_hw_polygons',
              'diagnostic_hw_vertices', 'diagnostic_overflows', 'diagnostic_underflows'):
        stats['max_'+k] = max(r[k] for r in complete.values())
    assert stats['max_total_scene_polygons'] <= 2003
    assert stats['max_total_scene_vertices'] <= 6065
    assert stats['max_diagnostic_overflows'] == stats['max_diagnostic_underflows'] == 0
    return views, stats


a, baseline = measure(args.baseline)
b, candidate = measure(args.candidate)
assert [v['camera'] for v in a] == [v['camera'] for v in b]
print(json.dumps(dict(baseline=baseline, candidate=candidate), indent=2))
