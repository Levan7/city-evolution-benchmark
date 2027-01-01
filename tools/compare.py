#!/usr/bin/env python3
"""Compare like-for-like CE Benchmark results without external packages."""
import argparse, json, pathlib, sys
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('results', nargs='+', type=pathlib.Path)
p.add_argument('--include-non-scoring', action='store_true')
args=p.parse_args()
groups={}
for file in args.results:
    try:
        data=json.loads(file.read_text(encoding='utf-8'))
        if not data.get('rankable') and not args.include_non_scoring:
            print(f'Skip non-scoring run: {file}',file=sys.stderr)
            continue
        key=tuple(data[k] for k in ('version','profile','width','height','vertices','triangles_per_frame','draws_per_frame','warmup_seconds','target_seconds_per_scene'))
        scenes=data['scenes']
        if len(scenes)!=3 or [s['name'] for s in scenes] != ['Riverfront','Alpine Crossing','City Lights']:
            raise ValueError('Unexpected scene list')
        groups.setdefault(key, []).append(data)
    except (OSError, KeyError, ValueError, TypeError) as exc:
        p.error(f'{file}: {exc}')
for key, runs in groups.items():
    print(f'\nCE Benchmark {key[0]} / {key[1]} / {key[2]}x{key[3]} / {key[5]:,} triangles / {key[6]} draws')
    print(f'{"API":8} {"Score":>9} {"River":>9} {"Alpine":>9} {"Lights":>9} {"1% min":>9}  Environment / adapter')
    for d in sorted(runs,key=lambda x: x.get('score') or 0,reverse=True):
        fps=[s['stats']['mean_fps'] for s in d['scenes']]
        low=min(s['stats']['slowest_1pct_mean_fps'] for s in d['scenes'])
        score=f"{d['score']:.0f}" if d.get('score') is not None else 'N/A'
        print(f"{d['api']:8} {score:>9} {fps[0]:9.2f} {fps[1]:9.2f} {fps[2]:9.2f} {low:9.2f}  {d.get('label') or d['platform']} / {d['adapter']}")
    if len({d['adapter'] for d in runs})!=1: print("Note: adapter names differ; confirm the same physical GPU for API comparisons.")
if not groups: print('No comparable scored results.')
