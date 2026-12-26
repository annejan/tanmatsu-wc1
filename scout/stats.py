#!/usr/bin/env python3
"""Summary of one or more hook.c output folders: flight.csv per view, in
million host instructions a frame, without the present; audio.csv."""
import csv, sys, os
def q(v, p): v = sorted(v); return v[min(len(v) - 1, int(len(v) * p))]
for d in sys.argv[1:]:
    print('==', d)
    p = os.path.join(d, 'flight.csv')
    if os.path.exists(p):
        g = {}
        for r in csv.DictReader(open(p)):
            try: v = {k: int(x) for k, x in r.items()}
            except (TypeError, ValueError): continue
            v['work'] = v['input'] + v['sim'] + v['render'] + v['cockpit']
            g.setdefault((v['view'], v['cockpitless']), []).append(v); g.setdefault('all', []).append(v)
        for k, rows in g.items():
            print(f"{k!s:10} frames {len(rows):5} ships<= {max(r['ships'] for r in rows)} objects<= {max(r['objects'] for r in rows)}", end='')
            for c in ('work', 'sim', 'render', 'cockpit'):
                x = [r[c] / 1e6 for r in rows]
                print(f"  {c} {q(x,.5):.3f}/{q(x,.99):.3f}/{max(x):.3f}", end='')
            print()
    p = os.path.join(d, 'audio.csv')
    if os.path.exists(p):
        a = [int(r['instr_per_s']) / 1e6 for r in csv.DictReader(open(p)) if r['instr_per_s']]
        if a: print(f"audio M/s median {q(a,.5):.1f} max {max(a):.1f}")
    p = os.path.join(d, 'present.csv')
    if os.path.exists(p):
        r = [x for x in csv.DictReader(open(p)) if x['peak_since_last']]
        print('heap peak', max(int(x['peak_since_last']) for x in r), 'last', r[-1]['heap'], 'presents', len(r))
