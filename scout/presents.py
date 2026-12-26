#!/usr/bin/env python3
"""present.csv by windows of time: pictures a second, million instructions a
picture and a second (main thread), heap. usage: presents.py file window_ms"""
import csv, sys
w = int(sys.argv[2]); g = {}
for r in csv.DictReader(open(sys.argv[1])):
    if not r['peak_since_last']: continue
    g.setdefault(int(r['ms']) // w, []).append((int(r['instr']), int(r['peak_since_last'])))
for k, v in sorted(g.items()):
    s = sorted(x[0] / 1e6 for x in v)
    print(f"{k*w/1000:6.1f} s  {len(v)*1000/w:5.1f}/s  median {s[len(s)//2]:7.3f} M  p90 {s[int(len(s)*.9)]:7.3f}  max {s[-1]:8.3f}  sum {sum(s)*1000/w:7.1f} M/s  heap peak {max(x[1] for x in v)}")
