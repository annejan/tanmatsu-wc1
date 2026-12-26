#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# What a frame of flight took, for each view: flight.csv of a scripted run.
# From the badge the numbers are milliseconds, from a PC with WC_COUNT=1
# (host/host_platform.c) millions of instructions.
#   tools/flight_report.py flight.csv...
#   tools/flight_report.py --rate pc.csv badge.csv
# --rate: milliseconds on the badge for a million instructions on the PC, for
# the frames that have the same number, view, ships and objects in both runs.
import csv,sys
def q(v,p): v=sorted(v); return v[min(len(v)-1,int(p*len(v)))]
def work(r): return (int(r['input'])+int(r['sim'])+int(r['render'])+int(r['cockpit']))/1000
if sys.argv[1:2]==['--rate']:
    pc,badge=(list(csv.DictReader(open(f))) for f in sys.argv[2:4]); g={}; skipped=0
    for a,b in zip(pc,badge):
        if any(a[k]!=b[k] for k in ('view','ships','objects')): skipped+=1; continue
        if work(a)<60 and work(b)<65: g.setdefault(a['view'],[]).append((work(a),work(b)))
    for k,v in sorted(g.items()):
        print('view %s: %d frames, %.2f million, %.2f ms a frame: %.2f ms a million; median of the frames %.2f'%(k,len(v),
              sum(a for a,_ in v)/len(v),sum(b for _,b in v)/len(v),sum(b for _,b in v)/sum(a for a,_ in v),q([b/a for a,b in v],.5)))
    sys.exit('%d frames differ and are left out'%skipped)
for f in sys.argv[1:]:
    rows=list(csv.DictReader(open(f))); print(f, len(rows))
    g={}
    for r in rows: g.setdefault(r['view'],[]).append(r)
    for k,rs in sorted(g.items()):
        w=[(int(r['input'])+int(r['sim'])+int(r['render'])+int(r['cockpit']))/1000 for r in rs]
        sh=[int(r['ships']) for r in rs]; pr=[int(r['present'])/1000 for r in rs]; sim=[int(r['sim'])/1000 for r in rs]
        hz=(int(rs[-1]['ms'])-int(rs[0]['ms']))/max(1,len(rs)-1)
        print(' view %s n %4d work med %.2f mean %.2f p90 %.2f p99 %.2f max %.2f | sim med %.2f | present %.2f | ships %.1f | %.1f ms/frame'%(k,len(rs),q(w,.5),sum(w)/len(w),q(w,.9),q(w,.99),max(w),q(sim,.5),q(pr,.5),sum(sh)/len(sh),hz))
