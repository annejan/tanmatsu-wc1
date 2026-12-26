#!/bin/sh
# Fly some missions by script, all on core 12. usage: missions.sh 32|64 dos|saga outroot "s:m s:m ..."
K=4000:A,14000:T,15000:L,16000:Space:3000,20000:Left:1500,22000:Space:3000,26000:Return,27000:A,37000:T,38000:Space:4000,43000:F5,48000:F6,53000:F4,56000:F1,57000:Up:2000,60000:Space:3000,64000:A,75000:F6,80000:F1,81000:A
K=$K,91000:Tab:2000,94000:F6,99000:F9,104000:F1
for x in $4; do s=${x%:*}; m=${x#*:}
SCOUT_SEC=110 SCOUT_KEYS=$K SCOUT_SHOTS=12000,20000,30000,39000,44000,49000,54000,61000,70000,76000,85000,95000,100000,108000 \
  taskset -c 12 timeout 150 "$(dirname "$0")/run.sh" $1 $2 $3/$2-s$s-m$m Origin s$s m$m l -k &
done; wait
